#!/bin/zsh
# Rebuild the gripper wrist board and export everything for fabrication.
#   scripts/make.sh            place + route + pour (build_board.py), then DRC/ERC and all exports
#   scripts/make.sh --export   skip the rebuild, only check and export
# Footprints and nets come from the schematic: after schematic edits, run Update PCB from Schematic (F8) first.
set -e
cd "$(dirname "$0")/.."
KP=/Applications/KiCad/KiCad.app/Contents/Frameworks/Python.framework/Versions/Current/bin/python3
K=kicad-cli
N=gripper-wrist-pcb; PCB=$N.kicad_pcb; SCH=$N.kicad_sch
mkdir -p build docs

if [ "$1" != "--export" ]; then
  $KP scripts/build_board.py $PCB 2>&1 | grep -v "wxApp\|stdpbase\|memory leak"; [ ${pipestatus[1]} -eq 0 ] || { echo "build_board.py failed"; exit 1 }
fi

$K pcb drc --schematic-parity --refill-zones --save-board --severity-error --severity-warning -o docs/drc.txt $PCB >/dev/null || true
$K sch erc --severity-error --severity-warning -o docs/erc.txt $SCH >/dev/null || true

# fabrication outputs, matching the Lion Circuits template plot settings: KiCad .gbr names (no Protel
# extensions), X2 attributes, job file, silk not clipped by mask, both paste layers; Excellon PTH/NPTH + map
rm -rf gerbers; mkdir -p gerbers
$K pcb export gerbers --no-protel-ext \
    --layers F.Cu,B.Cu,F.Mask,B.Mask,F.Paste,B.Paste,F.SilkS,B.SilkS,Edge.Cuts -o gerbers/ $PCB >/dev/null
$K pcb export drill --format excellon --excellon-separate-th --generate-map --map-format gerberx2 -o gerbers/ $PCB >/dev/null
rm -f ${N}_gerbers.zip; (cd gerbers && zip -q ../${N}_gerbers.zip *)

# documentation
$K sch export pdf -o docs/${N}_schematic.pdf $SCH >/dev/null
$K sch export svg -o docs/ $SCH >/dev/null
$K sch export bom --fields 'Reference,Value,Footprint,${QUANTITY}' --group-by Value,Footprint \
    -o docs/${N}_bom.csv $SCH >/dev/null
$K pcb export pos --format csv --units mm --side front -o docs/${N}_pos.csv $PCB >/dev/null
$K pcb render --side top    --background opaque --quality high --width 1800 --height 1350 -o docs/render_top.png $PCB >/dev/null
$K pcb render --side bottom --background opaque --quality high --width 1800 --height 1350 -o docs/render_bottom.png $PCB >/dev/null
$K pcb render --rotate '-40,0,25' --perspective --zoom 0.9 --background opaque --quality high \
    --width 1800 --height 1300 -o docs/render_iso.png $PCB >/dev/null
$K pcb export svg --mode-single -l F.Cu,F.SilkS,Edge.Cuts --exclude-drawing-sheet --page-size-mode 2 \
    -o docs/layout_front.svg $PCB >/dev/null
$K pcb export svg --mode-single -l B.Cu,B.SilkS,Edge.Cuts --exclude-drawing-sheet --page-size-mode 2 \
    -o docs/layout_back.svg $PCB >/dev/null

grep -E "^\*\* Found" docs/drc.txt || true
grep -E "ERC messages" docs/erc.txt || true
ls gerbers
