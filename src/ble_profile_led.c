/*
 * Flash the board's blue_led (profile index + 1) times when the active Bluetooth
 * profile changes: 1 flash for profile 0, 2 for profile 1, and so on. At boot (which
 * includes a sys reset and a wake from deep sleep) it first holds the LED on for one
 * long flash, so the keyboard turning on is not mistaken for a profile flash. When the
 * active profile's pairing is cleared (&bt BT_CLR) it flashes twice, for longer each time.
 *
 * The LED and the flash counters are only touched by flash_work_cb on the system
 * workqueue. The listener just records the requested count, so no lock is needed.
 */

#include <zephyr/kernel.h>
#include <zephyr/init.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/bluetooth/addr.h>
#include <zephyr/logging/log.h>

#include <zmk/event_manager.h>
#include <zmk/events/ble_active_profile_changed.h>

LOG_MODULE_REGISTER(ble_profile_led, CONFIG_ZMK_LOG_LEVEL);

#define NO_REQUEST -1

/* A request packs a kind and a number of flashes: (kind << 8) | count. */
#define REQUEST_PROFILE 0
#define REQUEST_CLEAR 1
#define MAKE_REQUEST(kind, count) (((kind) << 8) | (count))
#define CLEAR_FLASH_COUNT 2

static const struct gpio_dt_spec led = GPIO_DT_SPEC_GET(DT_NODELABEL(blue_led), gpios);

static struct k_work_delayable flash_work;

/* Shared with the listener, which can run on any thread. */
static atomic_t request = ATOMIC_INIT(NO_REQUEST);
static atomic_t last_profile = ATOMIC_INIT(-1);
static atomic_t last_open = ATOMIC_INIT(0);
static atomic_t led_ready = ATOMIC_INIT(0);

/* Owned by flash_work_cb. */
static bool led_on;
static uint8_t toggles_left;
static uint32_t on_ms;
static bool boot_flash_running;

static void set_led(bool on) {
    led_on = on;
    gpio_pin_set_dt(&led, on);
}

/* One tick per LED toggle; each flash is an on toggle followed by an off toggle. */
static void flash_work_cb(struct k_work *work) {
    if (!boot_flash_running) {
        atomic_val_t req = atomic_set(&request, NO_REQUEST);

        if (req != NO_REQUEST) {
            /* Restart from off with a gap, so a flash cut short is not read as the next one. */
            set_led(false);
            toggles_left = (req & 0xff) * 2;
            on_ms = (req >> 8) == REQUEST_CLEAR ? CONFIG_BLE_PROFILE_LED_CLEAR_MS
                                                : CONFIG_BLE_PROFILE_LED_FLASH_MS;
            k_work_schedule(&flash_work, K_MSEC(CONFIG_BLE_PROFILE_LED_FLASH_MS));
            return;
        }
    }

    if (toggles_left == 0) {
        boot_flash_running = false;
        if (atomic_get(&request) != NO_REQUEST) {
            k_work_schedule(&flash_work, K_NO_WAIT);
        }
        return;
    }

    set_led(!led_on);
    toggles_left--;

    /* After the last toggle, finish at once rather than waiting out one more gap, so a
     * profile flash queued behind the boot flash starts one gap later, not two. */
    k_timeout_t next =
        toggles_left == 0 ? K_NO_WAIT : K_MSEC(led_on ? on_ms : CONFIG_BLE_PROFILE_LED_FLASH_MS);
    k_work_schedule(&flash_work, next);
}

static void request_flash(int kind, int count) {
    atomic_set(&request, MAKE_REQUEST(kind, count));
    k_work_schedule(&flash_work, K_NO_WAIT);
}

/*
 * ZMK also raises this event when the active profile connects or disconnects, so a
 * profile flash only happens when the profile index actually changes. Clearing the
 * active profile's pairing raises it too, with the same index and the profile's
 * address reset to "any" (open), which is how a clear is told apart from the rest.
 */
static int ble_profile_led_listener(const zmk_event_t *eh) {
    const struct zmk_ble_active_profile_changed *ev = as_zmk_ble_active_profile_changed(eh);
    if (ev == NULL || !atomic_get(&led_ready)) {
        return ZMK_EV_EVENT_BUBBLE;
    }

    bool open = bt_addr_le_cmp(&ev->profile->peer, BT_ADDR_LE_ANY) == 0;
    bool was_open = atomic_set(&last_open, open);

    if (atomic_set(&last_profile, ev->index) != ev->index) {
        LOG_DBG("active profile %d, flashing %d times", ev->index, ev->index + 1);
        request_flash(REQUEST_PROFILE, ev->index + 1);
    } else if (open && !was_open) {
        LOG_DBG("profile %d cleared", ev->index);
        request_flash(REQUEST_CLEAR, CLEAR_FLASH_COUNT);
    }

    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(ble_profile_led, ble_profile_led_listener);
ZMK_SUBSCRIPTION(ble_profile_led, zmk_ble_active_profile_changed);

static int ble_profile_led_init(void) {
    k_work_init_delayable(&flash_work, flash_work_cb);

    if (!gpio_is_ready_dt(&led)) {
        LOG_ERR("LED GPIO is not ready");
        return -ENODEV;
    }

    int ret = gpio_pin_configure_dt(&led, GPIO_OUTPUT_INACTIVE);
    if (ret < 0) {
        LOG_ERR("Failed to configure LED GPIO: %d", ret);
        return ret;
    }

    atomic_set(&led_ready, 1);

#if IS_ENABLED(CONFIG_BLE_PROFILE_LED_BOOT_FLASH)
    /* One long flash: on for BOOT_MS, then off. A profile flash waits for it to finish. */
    on_ms = CONFIG_BLE_PROFILE_LED_BOOT_MS;
    boot_flash_running = true;
    toggles_left = 2;
    k_work_schedule(&flash_work, K_NO_WAIT);
#endif

    return 0;
}

SYS_INIT(ble_profile_led_init, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);
