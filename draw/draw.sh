#!/usr/bin/env bash
# Regenerate draw/bs_lp_60.svg from config/bs_lp_60.keymap.
#
# Needs keymap-drawer: `pip install keymap-drawer` (or `pipx install keymap-drawer`).
# Set KEYMAP to run a specific executable, e.g. KEYMAP="uvx --from keymap-drawer keymap".
set -euo pipefail

cd "$(dirname "$0")/.."
KEYMAP="${KEYMAP:-keymap}"

parsed="$(mktemp)"
trap 'rm -f "$parsed"' EXIT

$KEYMAP -c draw/config.yaml parse -z config/bs_lp_60.keymap > "$parsed"
$KEYMAP -c draw/config.yaml draw "$parsed" -j config/bs_lp_60.json > draw/bs_lp_60.svg

echo "wrote draw/bs_lp_60.svg"
