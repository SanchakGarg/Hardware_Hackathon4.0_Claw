"""Gripper wrist board: placement, outline, holes, silkscreen, 2-layer routing, GND pours.

Run with KiCad's bundled python (needs pcbnew + numpy):
    $KP scripts/build_board.py gripper-wrist-pcb.kicad_pcb
Idempotent: clears tracks, vias, zones, board drawings and mounting holes, then rebuilds them.
Footprints and nets come from the schematic (Update PCB from Schematic / MCP sync) beforehand.

Units mm. Board coordinates: origin = top-left board corner, x right, y down (top view).
"""
import os, sys, math, heapq
import numpy as np
import pcbnew

PCB = sys.argv[1]
OX, OY = 100.0, 80.0                     # board origin on the KiCad page
W, H, RC = 64.0, 70.0, 3.0               # board size, corner radius
HOLES = [(3.5, 3.5), (W - 3.5, 3.5), (3.5, H - 3.5), (W - 3.5, H - 3.5)]

M, T = pcbnew.FromMM, pcbnew.ToMM
V = lambda x, y: pcbnew.VECTOR2I(M(float(OX + x)), M(float(OY + y)))

# ------------------------------------------------------------------ placement: ref -> (x, y, rotation deg)
PLACE = {
    # power path along the top edge: DC in -> TVS/bulk -> P-FET switch -> ACS712 loop -> servo bulk -> tool header
    'J1': (4.5, 10.5, 270), 'C1': (10.5, 14.0, 0), 'D1': (21.0, 13.5, 90), 'C3': (24.5, 13.5, 90),
    'Q1': (29.0, 9.5, 0), 'R1': (29.0, 13.5, 0), 'Q2': (34.0, 14.0, 0), 'R2': (34.5, 18.5, 0), 'R3': (29.5, 18.5, 0),
    'J2': (38.5, 7.5, 0), 'C2': (48.0, 14.0, 0), 'C5': (57.0, 22.0, 90),
    'J4': (61.0, 11.0, 0), 'J6': (61.0, 25.0, 0),
    # ACS712 + LED ring headers between the circuit and the Glyph
    'J3': (9.5, 39.5, 90), 'J5': (48.6, 39.5, 90),
    # Glyph S3 Lucid in female headers, display up (flipped): USB end left, 16-pin row on top, 12-pin row at the bottom
    'U1': (32.0, 57.0, 0),
    # current sense divider
    'R4': (10.5, 32.0, 90), 'R5': (14.0, 32.0, 90), 'C4': (17.5, 32.0, 90),
    # buzzer + driver
    'BZ1': (24.2, 27.0, 0), 'Q4': (37.5, 29.5, 0), 'R12': (37.5, 34.0, 0),
    # servo PWM + pot feedback
    'R6': (45.0, 22.5, 0), 'R7': (45.0, 26.0, 0), 'R8': (50.0, 26.0, 90), 'C6': (53.5, 26.0, 90),
    # WS2812 level shifter
    'R9': (42.0, 33.5, 90), 'Q3': (46.0, 33.5, 0), 'R10': (50.0, 33.5, 90), 'R11': (53.5, 33.5, 90),
    'JP1': (44.5, 37.0, 0),
}
POWER = {'/+5V': 0.8128, '/+5V_SW': 0.8128, '/SERVO_5V': 0.8128}
# Lion Circuits template sizes (12 mil signal, 32 mil power, 32/16 mil vias, 12 mil gap), all above the fab limits
# (track >= 0.25, gap >= 0.254, drill >= 0.356, via OD >= 0.71)
SIG_W, CLR, VIA_D, VIA_DRILL, EDGE = 0.3048, 0.3048, 0.8128, 0.4064, 0.5
ZONE_CLR = 0.5                           # Lion template default zone clearance
FAB_TRACK, FAB_GAP, FAB_DRILL, FAB_VIA = 0.25, 0.254, 0.356, 0.71

# pin labels on the silkscreen, header ref -> labels for pin 1..n
PIN_LABELS = {
    'J3': ['5V', 'OUT', 'GND'], 'J5': ['5V', 'DIN', 'GND'],
    'J4': ['5V', 'GND', 'PWM', 'FB'], 'J6': ['BTN', 'GND'],
}

b = pcbnew.LoadBoard(PCB)
fps = {fp.GetReference(): fp for fp in b.GetFootprints()}

# ------------------------------------------------------------------ clean slate
junk = list(b.Zones()) + list(b.GetTracks()) + list(b.GetDrawings()) + \
       [fps.pop(r) for r in [r for r in fps if r.startswith('H') or r not in PLACE]]   # holes + parts dropped from the schematic
for item in junk: b.Remove(item)

# refresh footprints from their libraries: U1 always (project library, mirrored for the display-up Lucid),
# and any part whose footprint was changed in the schematic (Update PCB doesn't swap footprints by itself)
import re
SCH = PCB[:-len('.kicad_pcb')] + '.kicad_sch'
sch_fp = {}
for blk in re.split(r'\n\t\(symbol\n', open(SCH).read())[1:]:
    r = re.search(r'\(property "Reference" "([^"]+)"', blk); f = re.search(r'\(property "Footprint" "([^"]*)"', blk)
    if r and f and f.group(1): sch_fp[r.group(1)] = f.group(1)
FP_DIR = '/Applications/KiCad/KiCad.app/Contents/SharedSupport/footprints'
FP_IO = pcbnew.PCB_IO_MGR.FindPlugin(pcbnew.PCB_IO_MGR.KICAD_SEXP)   # one loader, reused (avoids a SWIG lifetime bug)
def fp_load(path, name): return FP_IO.FootprintLoad(path, name)
def lib_path(nick):
    return os.path.join(os.path.dirname(os.path.abspath(PCB)), 'lib', 'gripper.pretty') if nick == 'gripper' \
        else os.path.join(FP_DIR, nick + '.pretty')
# load every replacement first, then swap; keep the removed footprints referenced so Python doesn't free them
swaps = []
for ref in list(fps):
    want = sch_fp.get(ref)
    if not want or (ref != 'U1' and str(fps[ref].GetFPID().GetUniStringLibId()) == want): continue
    nick, name = want.split(':')
    swaps.append((ref, want, nick, name, fp_load(lib_path(nick), name)))
removed = []
for ref, want, nick, name, new in swaps:
    old = fps[ref]
    new.SetFPID(pcbnew.LIB_ID(nick, name)); new.SetReference(ref); new.SetValue(old.GetValue())
    new.SetPath(old.GetPath()); new.SetSheetname(old.GetSheetname()); new.SetSheetfile(old.GetSheetfile())
    nets = {p.GetNumber(): p.GetNet() for p in old.Pads()}
    for f in old.GetFields():                      # keep schematic fields (Datasheet, Description...) for parity
        if f.GetText() and new.HasField(f.GetName()): new.GetField(f.GetName()).SetText(f.GetText())
    new.SetExcludedFromBOM(old.IsExcludedFromBOM()); new.SetExcludedFromPosFiles(old.IsExcludedFromPosFiles())
    new.SetDNP(old.IsDNP())
    b.Remove(old); removed.append(old); b.Add(new); fps[ref] = new
    for p in new.Pads():
        if p.GetNumber() in nets: p.SetNet(nets[p.GetNumber()])
    if ref != 'U1': print('footprint swapped:', ref, '->', want)

tb = b.GetTitleBlock()
tb.SetTitle('Gripper Wrist Controller'); tb.SetRevision('A'); tb.SetDate('2026-12-17')
tb.SetComment(0, 'Fab: Lion Circuits template - 2 layer, 1.6 mm FR4, 35 um Cu, HAL, green mask / white silk')
b.SetTitleBlock(tb)

# ------------------------------------------------------------------ rules (fab-house 2-layer)
ds = b.GetDesignSettings()
ds.m_TrackMinWidth = M(FAB_TRACK); ds.m_ViasMinSize = M(FAB_VIA); ds.m_MinThroughDrill = M(FAB_DRILL)
ds.m_CopperEdgeClearance = M(EDGE); ds.m_HoleClearance = M(0.3048); ds.m_HoleToHoleMin = M(0.5)
ds.m_MinClearance = M(FAB_GAP)

# ------------------------------------------------------------------ place footprints
for ref, (x, y, r) in PLACE.items():
    fp = fps[ref]
    fp.SetPosition(V(x, y)); fp.SetOrientationDegrees(r)
    if fp.IsFlipped(): fp.Flip(fp.GetPosition(), False)
    rf = fp.Reference(); rf.SetTextSize(pcbnew.VECTOR2I(M(0.8), M(0.8))); rf.SetTextThickness(M(0.12))
    fp.Value().SetVisible(False)
# THT GND pin boxed in by tracks on F.Cu (only one thermal spoke fits): connect it solid instead
for ref, num in (('J5', '3'),):
    for p in fps[ref].Pads():
        if p.GetNumber() == num: p.SetLocalZoneConnection(pcbnew.ZONE_CONNECTION_FULL)
# JP1's two pads are 0.30 mm apart by design (solder jumper): above the 0.254 mm fab minimum, below the 12 mil
# netclass gap, so it gets a local clearance override
for p in fps['JP1'].Pads(): p.SetLocalClearance(M(FAB_GAP))
missing = set(fps) - set(PLACE)
if missing: sys.exit('unplaced: %s' % sorted(missing))

# reference text positions that would otherwise land on pads or other parts
REF_AT = {'C1': (10.5, 20.0), 'C2': (48.0, 20.0), 'BZ1': (28.0, 34.5), 'J1': (2.1, 13.2), 'J2': (41.2, 10.2),
          'D1': (19.0, 19.1), 'C3': (24.5, 17.0), 'Q1': (31.8, 9.5), 'R1': (26.2, 13.5), 'Q2': (36.8, 14.0),
          'R2': (37.4, 18.5), 'R3': (26.7, 18.5), 'C5': (55.0, 22.0), 'J4': (61.0, 8.6), 'J6': (61.0, 22.6),
          'R4': (10.5, 28.9), 'R5': (14.0, 28.9), 'C4': (17.5, 28.9), 'Q4': (40.3, 29.5), 'R12': (34.5, 34.0),
          'R6': (42.0, 22.5), 'R7': (42.0, 26.0), 'R8': (50.0, 22.9), 'C6': (53.5, 22.9),
          'R9': (42.0, 30.4), 'Q3': (46.0, 30.8), 'R10': (50.0, 30.4), 'R11': (53.5, 30.4), 'JP1': (44.5, 38.9)}
for ref, (x, y) in REF_AT.items():
    t = fps[ref].Reference(); t.SetPosition(V(x, y)); t.SetTextAngleDegrees(0)
    t.SetHorizJustify(pcbnew.GR_TEXT_H_ALIGN_CENTER)
for ref in ('J1', 'J2', 'J3', 'J4', 'J5', 'J6', 'U1'):   # named in their silkscreen badges instead
    fps[ref].Reference().SetVisible(False)

# mounting holes (board-only, so schematic parity stays clean)
for i, (x, y) in enumerate(HOLES, 1):
    lib = fp_load(os.path.join(FP_DIR, 'MountingHole.pretty'),
                               'MountingHole_3.2mm_M3')
    lib.SetReference('H%d' % i); lib.SetPosition(V(x, y))
    lib.SetBoardOnly(True); lib.SetExcludedFromBOM(True); lib.SetExcludedFromPosFiles(True)
    lib.Reference().SetVisible(False); lib.Value().SetVisible(False)
    b.Add(lib)

# ------------------------------------------------------------------ outline
def seg(layer, a, c, w):
    s = pcbnew.PCB_SHAPE(b); s.SetShape(pcbnew.SHAPE_T_SEGMENT); s.SetLayer(layer); s.SetWidth(M(w))
    s.SetStart(V(*a)); s.SetEnd(V(*c)); b.Add(s); return s

def arc(layer, centre, start, mid, end, w):
    s = pcbnew.PCB_SHAPE(b); s.SetShape(pcbnew.SHAPE_T_ARC); s.SetLayer(layer); s.SetWidth(M(w))
    s.SetArcGeometry(V(*start), V(*mid), V(*end)); b.Add(s)

k = RC * (1 - math.sqrt(0.5))
for a, c in [((RC, 0), (W - RC, 0)), ((W, RC), (W, H - RC)), ((W - RC, H), (RC, H)), ((0, H - RC), (0, RC))]:
    seg(pcbnew.Edge_Cuts, a, c, 0.05)
arc(pcbnew.Edge_Cuts, None, (W - RC, 0), (W - k, k), (W, RC), 0.05)
arc(pcbnew.Edge_Cuts, None, (W, H - RC), (W - k, H - k), (W - RC, H), 0.05)
arc(pcbnew.Edge_Cuts, None, (RC, H), (k, H - k), (0, H - RC), 0.05)
arc(pcbnew.Edge_Cuts, None, (0, RC), (k, k), (RC, 0), 0.05)

# ------------------------------------------------------------------ silkscreen
FS, BS = pcbnew.F_SilkS, pcbnew.B_SilkS

S = 0.8                                              # standard silkscreen text height

def text(s, x, y, h=S, rot=0, layer=FS, bold=False, align='C', knock=False, italic=False):
    t = pcbnew.PCB_TEXT(b); t.SetText(s); t.SetLayer(layer); t.SetPosition(V(x, y))
    t.SetTextSize(pcbnew.VECTOR2I(M(h), M(h))); t.SetTextThickness(M(h * (0.2 if bold else 0.15)))
    t.SetTextAngleDegrees(rot); t.SetItalic(italic)
    t.SetHorizJustify({'C': pcbnew.GR_TEXT_H_ALIGN_CENTER, 'L': pcbnew.GR_TEXT_H_ALIGN_LEFT,
                       'R': pcbnew.GR_TEXT_H_ALIGN_RIGHT}[align])
    if layer == BS: t.SetMirrored(True)
    if knock: t.SetIsKnockout(True)
    b.Add(t)

def btext(s, xb, y, h=S, bold=False, align='L'):
    """Back-side text placed as seen from the back (xb measured from the board's right edge in top view)."""
    text(s, W - xb, y, h, 0, BS, bold, align)

def pad_xy(ref, num):
    for p in fps[ref].Pads():
        if p.GetNumber() == str(num):
            q = p.GetPosition(); return T(q.x) - OX, T(q.y) - OY
    raise KeyError((ref, num))

def badge(s, x, y, h=S):                             # connector name, knocked out of a solid silk block
    text(s, x, y, h, bold=True, knock=True)

# ---- connectors: a badge with the connector's name + every pin named
for ref, labels in PIN_LABELS.items():
    for i, lab in enumerate(labels, 1):
        x, y = pad_xy(ref, i)
        if PLACE[ref][2] == 90:                       # horizontal rows: name under each pin, reading upwards
            text(lab, x, y + 2.0, S, 90, align='R')
        else:                                         # right-edge rows: name left of each pin
            text(lab, x - 1.9, y, S, 0, align='R')
def row_mid(ref, n): return (sum(pad_xy(ref, i)[0] for i in range(1, n + 1)) / n, pad_xy(ref, 1)[1])
x, y = row_mid('J3', 3); badge('J3  ACS712', x, y - 2.6)
x, y = row_mid('J5', 3); badge('J5  LED RING', x, y - 2.6)
badge('J4  TOOL', 60.85, pad_xy('J4', 4)[1] + 2.4)
badge('J6  BTN', 61.0, pad_xy('J6', 2)[1] + 2.3)
(x1, y1), (x2, y2) = pad_xy('J1', 1), pad_xy('J1', 2)
text('+5V', x1, y1 - 2.0); text('GND', x2, y2 + 2.0); badge('J1  DC IN', x2, y2 + 4.0)
(x1, y1), (x2, y2) = pad_xy('J2', 1), pad_xy('J2', 2)
text('IP+', x1, y1 - 2.2); text('IP-', x2, y2 - 2.2); badge('J2  ACS712 LOOP', (x1 + x2) / 2, y1 - 4.2)
text('BYPASS', 40.0, 37.0)

# ---- Glyph socket: pin names inside the module outline (readable with the module unplugged)
for num, lab in {19: '5V', 20: 'ISNS', 22: 'EN', 24: 'BUZ', 25: 'LED', 26: 'PWM', 27: 'FB', 28: 'BTN'}.items():
    x, y = pad_xy('U1', num); text(lab, x, y - 1.6, S, 90, align='L')
for num, lab in {2: '3V3', 3: '3V3', 4: 'GND', 16: 'GND'}.items():
    x, y = pad_xy('U1', num); text(lab, x, y + 1.6, S, 90, align='R')
badge('GLYPH S3 LUCID', 33.0, 56.4, 1.2)
text('display up  ·  USB-C to the left', 33.0, 58.6, italic=True)
text('<< USB-C', 10.0, 50.2)

# ---- section captions
text('SERVO SWITCH', 31.5, 5.6, italic=True)
text('CURRENT SENSE', 14.0, 27.4, italic=True)
text('LEVEL SHIFT', 48.5, 28.9, italic=True)

# ---- title
text('GRIPPER WRIST', 3.0, 22.8, 1.5, bold=True, align='L')
text('tool-changer controller', 3.0, 24.6, align='L')
text('rev A  ·  5V 2A', 3.0, 26.0, align='L')

# ---- back: title, logo and a wiring / GPIO guide (the inside of the Glyph footprint is empty on this side)
btext('GRIPPER WRIST', W / 2, 31.4, 1.6, bold=True, align='C')
btext('magnetic tool-changer controller  ·  rev A', W / 2, 33.6, align='C')
def logo(cx, cy, r=1.3, layer=BS, w=0.3):            # palm + three two-joint fingers at 120 deg
    c = pcbnew.PCB_SHAPE(b); c.SetShape(pcbnew.SHAPE_T_CIRCLE); c.SetLayer(layer); c.SetWidth(M(w))
    c.SetCenter(V(cx, cy)); c.SetEnd(V(cx + r, cy)); b.Add(c)
    for a0 in (-90, 30, 150):
        a = math.radians(a0); p0 = (cx + r * math.cos(a), cy + r * math.sin(a))
        p1 = (cx + 2.6 * r * math.cos(a), cy + 2.6 * r * math.sin(a))
        a2 = a + math.radians(35); p2 = (p1[0] + 1.2 * r * math.cos(a2), p1[1] + 1.2 * r * math.sin(a2))
        seg(layer, p0, p1, w); seg(layer, p1, p2, w)
logo(W / 2, 39.6)

gy = 50.0; LH = 1.45
btext('WIRING', 6.0, gy, 1.0, bold=True)
for k, (j, what, pins) in enumerate([('J1', 'DC jack', '+5V  GND'),
                                     ('J2', 'ACS712 screw terminals', 'IP+  IP-'),
                                     ('J3', 'ACS712 header', 'VCC  OUT  GND'),
                                     ('J4', 'wrist magnets', '5V  GND  PWM  FB'),
                                     ('J5', 'LED ring', '5V  DIN  GND'),
                                     ('J6', 'push button', 'BTN  GND')], 1):
    btext(j, 6.0, gy + k * LH); btext(what, 9.5, gy + k * LH); btext(pins, 26.0, gy + k * LH)
btext('GLYPH GPIO', 41.0, gy, 1.0, bold=True)
for k, (g, what) in enumerate([('1', 'servo PWM'), ('2', 'LED data'), ('4', 'servo FB'), ('5', 'button'),
                               ('6', 'buzzer'), ('8', 'servo EN'), ('10', 'current')], 1):
    btext('GPIO' + g, 41.0, gy + k * LH * 0.88); btext(what, 49.0, gy + k * LH * 0.88)
btext('!  never connect USB-C and the 5V adapter at the same time', W / 2, 63.4, align='C')

# ================================================================== router
G = 0.2                                              # grid pitch
NX, NY = int(round(W / G)) + 1, int(round(H / G)) + 1
XS = np.arange(NX) * G; YS = np.arange(NY) * G
LAYERS = [pcbnew.F_Cu, pcbnew.B_Cu]
MARGIN = 0.15                                        # raster slack (cell centre vs real copper edge)

net_names = {}
for p in b.GetPads():
    if p.GetNetCode() > 0: net_names[p.GetNetCode()] = p.GetNetname()
GND = [c for c, n in net_names.items() if n == '/GND'][0]

# owner[layer][y, x]: -1 free, -2 keep-out (edge / NPTH), else net code
owner = [np.full((NY, NX), -1, np.int32) for _ in LAYERS]
xx, yy = np.meshgrid(XS, YS)

def mark_edge():
    inside = (xx >= EDGE) & (xx <= W - EDGE) & (yy >= EDGE) & (yy <= H - EDGE)
    for (cx, cy) in [(RC, RC), (W - RC, RC), (RC, H - RC), (W - RC, H - RC)]:
        q = ((xx < RC) if cx == RC else (xx > W - RC)) & ((yy < RC) if cy == RC else (yy > H - RC))
        inside &= ~(q & (np.hypot(xx - cx, yy - cy) > RC - EDGE))
    for o in owner: o[~inside] = -2
    for (hx, hy) in HOLES:
        for o in owner: o[np.hypot(xx - hx, yy - hy) <= 1.6 + 0.3] = -2

def mark_pad(p):
    bb = p.GetBoundingBox()
    x0, x1 = T(bb.GetLeft()) - OX, T(bb.GetRight()) - OX
    y0, y1 = T(bb.GetTop()) - OY, T(bb.GetBottom()) - OY
    i0, i1 = max(0, int(math.floor(x0 / G))), min(NX - 1, int(math.ceil(x1 / G)))
    j0, j1 = max(0, int(math.floor(y0 / G))), min(NY - 1, int(math.ceil(y1 / G)))
    net = p.GetNetCode() if p.GetNetCode() > 0 else -2
    cells = []
    for j in range(j0, j1 + 1):
        for i in range(i0, i1 + 1):
            if p.HitTest(V(i * G, j * G), 0): cells.append((j, i))
    if not cells:                                     # tiny pad: at least its centre cell
        q = p.GetPosition(); cells = [(int(round((T(q.y) - OY) / G)), int(round((T(q.x) - OX) / G)))]
    for li, L in enumerate(LAYERS):
        if p.IsOnLayer(L) or p.GetAttribute() == pcbnew.PAD_ATTRIB_NPTH:
            for (j, i) in cells: owner[li][j, i] = net
    if p.GetDrillSize().x > 0 and p.GetAttribute() == pcbnew.PAD_ATTRIB_NPTH:
        pass
    return cells

def disk(r):
    n = int(math.ceil(r / G))
    return [(dj, di) for dj in range(-n, n + 1) for di in range(-n, n + 1) if math.hypot(dj, di) * G <= r + 1e-9]

def dilate(mask, r):
    out = np.zeros_like(mask)
    for dj, di in disk(r):
        sj = slice(max(0, dj), NY + min(0, dj)); tj = slice(max(0, -dj), NY + min(0, -dj))
        si = slice(max(0, di), NX + min(0, di)); ti = slice(max(0, -di), NX + min(0, -di))
        out[tj, ti] |= mask[sj, si]
    return out

def mark_line(li, net, a, c, half):
    (ax, ay), (cx, cy) = a, c
    x0, x1 = min(ax, cx) - half - G, max(ax, cx) + half + G
    y0, y1 = min(ay, cy) - half - G, max(ay, cy) + half + G
    i0, i1 = max(0, int(x0 / G)), min(NX - 1, int(x1 / G) + 1)
    j0, j1 = max(0, int(y0 / G)), min(NY - 1, int(y1 / G) + 1)
    px, py = xx[j0:j1 + 1, i0:i1 + 1], yy[j0:j1 + 1, i0:i1 + 1]
    dx, dy = cx - ax, cy - ay; L2 = dx * dx + dy * dy
    t = np.clip(((px - ax) * dx + (py - ay) * dy) / L2, 0, 1) if L2 > 0 else 0
    d = np.hypot(px - (ax + t * dx), py - (ay + t * dy))
    sub = owner[li][j0:j1 + 1, i0:i1 + 1]
    sub[(d <= half) & (sub == -1)] = net

mark_edge()
pad_cells = {}                                       # (ref, num) -> (net, cells, layer indices)
pad_geo = {}                                         # (ref, num) -> (cx, cy, half-w, half-h) mm
for fp in b.GetFootprints():
    for p in fp.Pads():
        cells = mark_pad(p)
        lis = [li for li, L in enumerate(LAYERS) if p.IsOnLayer(L)]
        pad_cells[(fp.GetReference(), p.GetNumber())] = (p.GetNetCode(), cells, lis)
        q, bb = p.GetPosition(), p.GetBoundingBox()
        pad_geo[(fp.GetReference(), p.GetNumber())] = (T(q.x) - OX, T(q.y) - OY, T(bb.GetWidth()) / 2, T(bb.GetHeight()) / 2)

drill_bad = np.zeros((NY, NX), bool)
for p in b.GetPads():
    if p.GetDrillSize().x > 0:
        q = p.GetPosition(); px, py = T(q.x) - OX, T(q.y) - OY
        drill_bad |= np.hypot(xx - px, yy - py) <= T(p.GetDrillSize().x) / 2 + VIA_DRILL / 2 + 0.5 + MARGIN

DIRS = [(0, 1, 1.0), (1, 0, 1.0), (0, -1, 1.0), (-1, 0, 1.0),
        (1, 1, 1.414), (1, -1, 1.414), (-1, 1, 1.414), (-1, -1, 1.414)]
LAYER_COST = [1.0, 1.6]                              # keep B.Cu mostly for the GND pour
VIA_COST = 12.0

EXIT = 0.6                                           # straight track out of each pad, beyond its edge

def route_net(net, width, strict=True):
    """Route one net as a tree. strict: every track leaves/enters a pad at 90 deg via a straight stub
    from the pad centre (and tracks may not cut across this net's own pads)."""
    half = width / 2
    foreign = [(o != -1) & (o != net) for o in owner]
    blocked = [dilate(f, half + CLR + MARGIN) for f in foreign]
    via_bad = dilate(foreign[0], VIA_D / 2 + CLR + MARGIN) | dilate(foreign[1], VIA_D / 2 + CLR + MARGIN) | drill_bad
    pads = [(k, v) for k, v in pad_cells.items() if v[0] == net]
    own = [np.zeros((NY, NX), bool) for _ in LAYERS]
    for _, (n_, cells, lis) in pads:
        for li in lis:
            for (j, i) in cells: own[li][j, i] = True
    # the A* / straightening may not run over (or graze) this net's own pads: they're reached via the stubs
    bl = [blocked[li] | dilate(own[li], half + G) for li in range(2)] if strict else blocked

    # ---- path straightening: replace the grid staircase with the longest clear 1- or 2-segment 0/45/90 hops
    def seg_cells(a, c):
        sj, si = int(np.sign(c[0] - a[0])), int(np.sign(c[1] - a[1]))
        n = max(abs(c[0] - a[0]), abs(c[1] - a[1]))
        return [(a[0] + k * sj, a[1] + k * si) for k in range(n + 1)]
    def seg_clear(li, a, c, ok):
        m = bl[li]; prev = None
        for cell in seg_cells(a, c):
            if m[cell] and cell not in ok: return False
            if prev and prev[0] != cell[0] and prev[1] != cell[1]:
                for q in ((prev[0], cell[1]), (cell[0], prev[1])):
                    if m[q] and q not in ok: return False
            prev = cell
        return True
    def octi(li, a, c, ok):
        dj, di = c[0] - a[0], c[1] - a[1]
        if dj == 0 or di == 0 or abs(dj) == abs(di):
            return [a, c] if seg_clear(li, a, c, ok) else None
        m = min(abs(dj), abs(di)); sj, si = int(np.sign(dj)), int(np.sign(di))
        for mid in ((a[0] + sj * m, a[1] + si * m), (c[0] - sj * m, c[1] - si * m)):
            if seg_clear(li, a, mid, ok) and seg_clear(li, mid, c, ok): return [a, mid, c]
        return None
    def corners(pts):
        d = lambda a, c: (int(np.sign(c[0] - a[0])), int(np.sign(c[1] - a[1])))
        out = [pts[0]]
        for a, c, e in zip(pts, pts[1:], pts[2:]):
            if d(a, c) != d(c, e): out.append(c)
        out.append(pts[-1])
        return out
    def smooth(li, cells):
        ok = set(cells); out = [cells[0]]; k = 0; n = len(cells)
        while k < n - 1:
            for j in range(n - 1, k, -1):
                hop = octi(li, cells[k], cells[j], ok)
                if hop: out += hop[1:]; k = j; break
            else:
                out.append(cells[k + 1]); k += 1
        return corners(out)

    # ---- 90 degree pad escapes: straight stub from the pad centre, EXIT mm past the pad edge
    def escapes(key, v):
        if not strict: return {}
        _, cells, lis = v
        cx, cy, hx, hy = pad_geo[key]
        c0 = (int(round(cy / G)), int(round(cx / G))); cs = set(cells)
        out = {}
        for dj, di, h in ((0, 1, hx), (0, -1, hx), (1, 0, hy), (-1, 0, hy)):
            L = int(math.ceil((h + EXIT) / G))
            stub = [(c0[0] + n * dj, c0[1] + n * di) for n in range(L + 1)]
            if not all(0 <= j < NY and 0 <= i < NX for j, i in stub): continue
            for li in lis:
                if all(not blocked[li][c] or c in cs for c in stub):
                    out[(li,) + stub[-1]] = (li, stub)
        return out

    copper = set()                       # (li, j, i) cells of copper laid for this net (tracks, stubs)
    seeds_x = {}                         # extra A* seeds: escape ends of connected pads -> stub (or None)
    def connect(key, v):
        e = escapes(key, v)
        if e: seeds_x.update(e)
        else:
            for (j, i) in v[1]:
                for li in v[2]: seeds_x[(li, j, i)] = None
        for (j, i) in v[1]:
            for li in v[2]: copper.add((li, j, i))
    tracks, vias = [], []
    def lay(li, pts):
        for a, c in zip(pts, pts[1:]):
            tracks.append((li, (a[1] * G, a[0] * G), (c[1] * G, c[0] * G), width))
            for (j, i) in seg_cells(a, c): copper.add((li, j, i))

    connect(*pads[0]); todo = pads[1:]
    while todo:
        ref = np.array([[j, i] for (_, j, i) in (copper | set(seeds_x))])
        todo.sort(key=lambda kv: np.min(np.abs(ref - np.array(kv[1][1][0])).sum(1)))
        key, v = todo.pop(0)
        tcells = {(li, j, i) for (j, i) in v[1] for li in v[2]}
        if tcells & copper: connect(key, v); continue
        target = escapes(key, v) or {s: None for s in tcells}
        tc = np.array([[j, i] for (_, j, i) in target]).mean(0)
        h = lambda j, i: math.hypot(j - tc[0], i - tc[1]) * 0.999
        dist = {}; prev = {}; pq = []
        trk = [s for s in copper if not bl[s[0]][s[1], s[2]]]
        for s in trk:
            dist[s] = 0.0; heapq.heappush(pq, (h(s[1], s[2]), 0.0, s))
        for s, st in seeds_x.items():
            g0 = 0.0 if st is None else len(st[1]) * 0.5
            if g0 < dist.get(s, 1e18):
                dist[s] = g0; heapq.heappush(pq, (g0 + h(s[1], s[2]), g0, s))
        found = None
        while pq:
            f, g, s = heapq.heappop(pq)
            if g > dist.get(s, 1e18): continue
            if s in target: found = s; break
            li, j, i = s
            for dj, di, c in DIRS:
                nj, ni = j + dj, i + di
                if not (0 <= nj < NY and 0 <= ni < NX): continue
                n = (li, nj, ni)
                if bl[li][nj, ni] and n not in target: continue
                if dj and di and (bl[li][j, ni] or bl[li][nj, i]) and n not in target: continue
                ng = g + c * LAYER_COST[li]
                if ng < dist.get(n, 1e18):
                    dist[n] = ng; prev[n] = s; heapq.heappush(pq, (ng + h(nj, ni), ng, n))
            if not via_bad[j, i] and not own[0][j, i] and not own[1][j, i]:
                n = (1 - li, j, i)
                if not bl[1 - li][j, i]:
                    ng = g + VIA_COST
                    if ng < dist.get(n, 1e18):
                        dist[n] = ng; prev[n] = s; heapq.heappush(pq, (ng + h(j, i), ng, n))
        if found is None:
            return None
        path = [found]
        while path[-1] in prev: path.append(prev[path[-1]])
        path.reverse()
        # stubs: from the start pad's centre out to the path, and from the path into the target pad's centre
        st = seeds_x.get(path[0]) if path[0] not in copper else None
        if st: lay(st[0], [st[1][0], st[1][-1]])
        run = [path[0]]
        def flush(run):
            if len(run) < 2:
                copper.add(run[0]); return
            lay(run[0][0], smooth(run[0][0], [(s[1], s[2]) for s in run]))
        for s in path[1:]:
            if s[0] != run[-1][0]:
                flush(run); vias.append((s[2] * G, s[1] * G)); run = [s]
            else:
                run.append(s)
        flush(run)
        st = target.get(found)
        if st: lay(st[0], [st[1][-1], st[1][0]])
        connect(key, v)
    for (li, a, c, w) in tracks: mark_line(li, net, a, c, w / 2)
    for (x, y) in vias:
        for li in (0, 1): mark_line(li, net, (x, y), (x, y), VIA_D / 2)
        drill_bad[np.hypot(xx - x, yy - y) <= VIA_DRILL + 0.5 + MARGIN] = True
    return tracks, vias

# route; if a net fails, start over with the failed nets routed first (rip-up and reorder)
owner0 = [o.copy() for o in owner]; drill0 = drill_bad.copy()
first = []
for attempt in range(6):
    for li in range(2): owner[li][:] = owner0[li]
    drill_bad[:] = drill0
    order = sorted([c for c in net_names if c != GND],
                   key=lambda c: (first.index(c) if c in first else len(first),
                                  0 if net_names[c] in POWER else 1,
                                  sum(1 for v in pad_cells.values() if v[0] == c)))
    results, failed = [], []
    for code in order:
        name = net_names[code]
        w = POWER.get(name, SIG_W)
        res = route_net(code, w)
        if res is None and w > 0.5:
            res = route_net(code, 0.5)
        if res is None: failed.append(code)
        else: results.append((name, w, res))
    if not failed: break
    print('pass %d: failed %s, retrying with them first' % (attempt + 1, [net_names[c] for c in failed]))
    first = failed + [c for c in first if c not in failed]
failed = [net_names[c] for c in failed]

for name, w, (tracks, vias) in results:
    ni = b.FindNet(name)
    for (li, a, c, wd) in tracks:
        if a == c: continue
        t = pcbnew.PCB_TRACK(b); t.SetStart(V(*a)); t.SetEnd(V(*c)); t.SetWidth(M(wd))
        t.SetLayer(LAYERS[li]); t.SetNet(ni); b.Add(t)
    for (x, y) in vias:
        v = pcbnew.PCB_VIA(b); v.SetPosition(V(x, y)); v.SetWidth(M(VIA_D)); v.SetDrill(M(VIA_DRILL))
        v.SetNet(ni); b.Add(v)
    print('routed %-12s w=%.2f  %3d segs %2d vias' % (name, w, len(tracks), len(vias)))

# ------------------------------------------------------------------ GND: one via beside every SMD GND pad (no stitching grid)
gnd = b.FindNet('/GND')
via_free = ~(dilate((owner[0] != -1) & (owner[0] != GND), VIA_D / 2 + CLR + MARGIN) |
             dilate((owner[1] != -1) & (owner[1] != GND), VIA_D / 2 + CLR + MARGIN) | drill_bad)
placed = []
def put_gnd_via(x, y):
    v = pcbnew.PCB_VIA(b); v.SetPosition(V(x, y)); v.SetWidth(M(VIA_D)); v.SetDrill(M(VIA_DRILL))
    v.SetNet(gnd); b.Add(v); placed.append((x, y))
    for li in (0, 1): mark_line(li, GND, (x, y), (x, y), VIA_D / 2)
    j, i = int(round(y / G)), int(round(x / G))
    for dj, di in disk(VIA_D + 0.5):
        if 0 <= j + dj < NY and 0 <= i + di < NX: via_free[j + dj, i + di] = False

stub_free = ~(dilate((owner[0] != -1) & (owner[0] != GND), 0.2 + CLR + MARGIN))
for (ref, num), (net, cells, lis) in pad_cells.items():
    if net != GND or lis != [0]: continue
    cx, cy, hx, hy = pad_geo[(ref, num)]
    best = None
    for extra in np.arange(VIA_D / 2 + 0.25, 2.6, G):          # straight out of the pad along x or y
        for dx, dy, h in ((0, 1, hy), (0, -1, hy), (1, 0, hx), (-1, 0, hx)):
            x, y = cx + dx * (h + extra), cy + dy * (h + extra)
            j, i = int(round(y / G)), int(round(x / G))
            if not (0 <= j < NY and 0 <= i < NX and via_free[j, i]): continue
            n = int(math.ceil((h + extra) / G))
            line = [(int(round(cy / G)) + k * dy, int(round(cx / G)) + k * dx) for k in range(n + 1)]
            if all(stub_free[c] for c in line):
                best = (x, y); break                           # exactly on the pad's axis (not grid-snapped)
        if best: break
    pts = [(cx, cy), best] if best else None
    if not best:                                               # fallback: straight out of the pad, then one bend
        def clear_line(p0, p1):
            n = int(math.ceil(math.hypot(p1[0] - p0[0], p1[1] - p0[1]) / (G / 2))) + 1
            return all(stub_free[int(round((p0[1] + (p1[1] - p0[1]) * k / n) / G)),
                                 int(round((p0[0] + (p1[0] - p0[0]) * k / n) / G))] for k in range(n + 1))
        for dx, dy, h in ((0, 1, hy), (0, -1, hy), (1, 0, hx), (-1, 0, hx)):
            e = (cx + dx * (h + EXIT), cy + dy * (h + EXIT))
            if not clear_line((cx, cy), e): continue
            for r in np.arange(0.6, 2.6, G):
                for ang in range(0, 360, 45):
                    x = e[0] + r * math.cos(math.radians(ang)); y = e[1] + r * math.sin(math.radians(ang))
                    j, i = int(round(y / G)), int(round(x / G))
                    if 0 <= j < NY and 0 <= i < NX and via_free[j, i] and clear_line(e, (x, y)):
                        best = (x, y); pts = [(cx, cy), e, best]; break
                if best: break
            if best: break
    if best:
        put_gnd_via(*best)
        for p0, p1 in zip(pts, pts[1:]):
            t = pcbnew.PCB_TRACK(b); t.SetStart(V(*p0)); t.SetEnd(V(*p1)); t.SetWidth(M(0.4))
            t.SetLayer(pcbnew.F_Cu); t.SetNet(gnd); b.Add(t)
    else:
        print('no GND via near', ref, num)

# ------------------------------------------------------------------ GND pours on both layers
for L in (pcbnew.F_Cu, pcbnew.B_Cu):
    z = pcbnew.ZONE(b); z.SetLayer(L); z.SetNet(gnd)
    z.SetLocalClearance(M(ZONE_CLR)); z.SetMinThickness(M(FAB_TRACK))
    z.SetPadConnection(pcbnew.ZONE_CONNECTION_THT_THERMAL)   # SMD pads solid, THT pads thermal (easy to solder)
    z.SetThermalReliefGap(M(0.3)); z.SetThermalReliefSpokeWidth(M(0.5))
    z.SetIslandRemovalMode(pcbnew.ISLAND_REMOVAL_MODE_ALWAYS)
    o = z.Outline(); o.NewOutline()
    for (x, y) in [(0, 0), (W, 0), (W, H), (0, H)]: o.Append(M(float(OX + x)), M(float(OY + y)))
    b.Add(z)
pcbnew.ZONE_FILLER(b).Fill(b.Zones())

pcbnew.SaveBoard(PCB, b)
print('GND vias:', len(placed))
print('FAILED:', failed if failed else 'none')
