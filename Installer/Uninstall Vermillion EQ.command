#!/bin/bash
# Removes only what the Vermillion EQ installer put on this Mac.
items=("/Library/Audio/Plug-Ins/Components/Vermillion EQ.component" "/Library/Audio/Plug-Ins/VST3/Vermillion EQ.vst3" "/Applications/Vermillion EQ.app")
echo "This removes Vermillion EQ from your Mac:"; for i in "${items[@]}"; do [ -e "$i" ] && echo "  $i"; done
if [ "${1:-}" != "--yes" ]; then read -r -p "Type y to continue: " a; [ "$a" = "y" ] || { echo "Nothing was removed."; exit 0; }; fi
echo "macOS may ask for your password."
for i in "${items[@]}"; do if [ -e "$i" ]; then sudo rm -rf "$i"; fi; done
for p in au vst3 app; do sudo pkgutil --forget "com.vermillyons.vermillioneq.pkg.$p" >/dev/null 2>&1; done
left=0; for i in "${items[@]}"; do [ -e "$i" ] && { echo "Could not remove $i"; left=1; }; done
[ $left = 0 ] && echo "Done. Vermillion EQ is removed. Presets you saved are still in Library/Audio/Presets/Vermillyons."; exit $left
