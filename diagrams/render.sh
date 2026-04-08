#!/usr/bin/env bash
# Render all KiCad schematics in this directory to SVG.
# Output: <name>.svg alongside each <name>.kicad_sch
# Requires: kicad-cli (KiCad 7+)
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

for sch in "$SCRIPT_DIR"/*.kicad_sch; do
    base="$(basename "$sch" .kicad_sch)"
    svg="$SCRIPT_DIR/$base.svg"
    echo "Rendering $base.kicad_sch → $base.svg"
    # kicad-cli outputs <name>.svg into the specified directory
    kicad-cli sch export svg \
        --output "$SCRIPT_DIR" \
        --no-background-color \
        "$sch"
    if command -v scour &>/dev/null; then
        echo "Optimizing $base.svg"
        scour -i "$svg" -o "$svg.opt" \
            --enable-viewboxing \
            --enable-id-stripping \
            --shorten-ids \
            --remove-metadata \
            --strip-xml-prolog \
            --indent=none \
            2>/dev/null && mv "$svg.opt" "$svg"
    fi
done

echo "Done."
