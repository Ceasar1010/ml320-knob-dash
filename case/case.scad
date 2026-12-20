// ML320 knob dash - printed parts (version 1, first sample)
// OpenSCAD: every size is a named number below. Pick a part with -D 'part="..."':
//   "adapter"  ring that replaces the display's acrylic back plate
//   "pod"      rear cup, screws onto the adapter from the sides
//   "obdbox"   small box for the buck converter, near the OBD port
//   "obdlid"   its lid
//   "cableplug" fills the pod's cable slot under the cable (slides in from the back)
//   "assembly" everything in place with stand-in boards (preview only)
//   "exploded" pod pulled apart (preview only)
// Export: openscad -o pod.stl -D 'part="pod"' case.scad
//
// Two parts at the display:
//  ADAPTER ring replaces the display's acrylic back plate and is held by the
//  display's OWN two M2.5 screws (no new M2.5 screws needed). Its skirt holds
//  two M3 heat-set inserts (M3 x 4 x 4.2: hole 4.0 x 7 deep) facing sideways.
//  POD (cup) slides over the skirt and is held by two M3 x 8 screws through
//  its side wall into those inserts (button heads, recessed flush), so it comes off without touching the
//  magnet plate. The CAN module and 3.3 V regulator sit inside on VHB tape.
//  The flat back takes a 40 mm round steel phone-mount plate in a pocket.

part = "assembly";

$fn = 96;

// ---------- display (Elecrow CrowPanel 1.28" rotary) ----------
disp_d     = 48.0;   // body diameter (spec: 48 x 48 x 33)
disp_h     = 33.0;   // body depth incl. knob
body_d     = 46.48;  // widest part of the body between back plate and knob (measured)
band_len   = 16.5 + 2.46;   // back face of the acrylic plate to just below the turning knob: 16.5 measured,
                            // + 2.46 because the first sleeve print came out that much short
// Back-plate screw positions, measured on the acrylic plate: holes 37.93 mm apart
// (centre to centre, on a line through the middle), 2.5 mm holes for M2.5 screws.
// Angle is seen from the BACK of the display, 0 = right, 90 = up. The model's
// +Z points toward the display, so the code mirrors it: model angle = 180 - a.
screw_r    = 37.93 / 2;
screw_a    = [45, 225];

// ---------- pod ----------
pod_d      = 48.0;   // outside diameter, flush with the display
wall       = 2.0;
back_t     = 2.4;    // back wall thickness
inner_h    = 15.0;   // room inside for CAN module, regulator, plugs and wires
pod_h      = back_t + inner_h;
edge_ch    = 1.0;    // chamfer on the back edge

// adapter ring
plexi_t    = 1.92;   // thickness of the acrylic plate it replaces (measured)
head_cb    = 1.8;    // recess for the display's own M2.5 screw heads
ring_t     = plexi_t + head_cb;
ring_id    = 34;
ring_od    = body_d - 0.1;   // flush with the display body, fits inside the sleeve
skirt_od   = 43.6;   // slides inside the pod (pod inside = 44)
skirt_t    = 1.8;
skirt_h    = 8;
screw_hole = 2.8;    // display's M2.5 screws
head_d     = 5.0;
ins_hole   = 4.0;    // M3 heat-set insert, kit rule: hole = D3
ins_depth  = 7;      // deep enough that an M3 x 8 screw doesn't bottom out
side_z     = 13.4;   // height of the two side screws
side_hole  = 3.4;    // M3 clearance in the pod wall
head_rec_d = 6.2;    // recess for a button-head M3 (ISO 7380: head 5.7 x 1.65), so it sits flush
head_rec_h = 1.9;    // leaves 1.1 mm of wall under the head

plate_d    = 40.4;   // 40 mm round magnet plate + clearance
plate_t    = 0.6;    // pocket depth (plates are ~0.5 mm)

cable_w    = 8.0;    // cable slot width = thickness of the cable where it passes the wall (measured 8 mm)
cable_h    = 7.0;    // the cable sits at the top of the slot, against the sleeve
// The cable slot is open through the BACK edge, so the finished harness (boards and plugs
// already on the end) drops in from behind instead of being threaded through a hole.
// A separate CABLE PLUG then slides in from the back and fills the slot under the cable,
// with a round seat for the cable on top and a zip-tie hole in its inner tab.
slot_in    = 18.9;   // slot starts this far from the centre: the inner tab of the plug passes the floor here
plug_clear = 0.1;    // per side; plug is a snug slide fit (raise to 0.15 if PPA-CF is tight)
tie_hole   = [1.6, 3.2];   // zip-tie hole through the tab, radial x height
cable_a    = 270;    // where the cable leaves (270 = bottom)

tie_w      = 3.5;    // zip-tie bar inside, next to the cable notch
tie_h      = 2.0;

// stand-in boards (typical sizes; real ones measured when they arrive)
can_size   = [23, 16, 5];   // SN65HVD230 breakout
reg_size   = [12, 11, 4];   // AMS1117-3.3 mini board

// ---------- sleeve (pod wall carried forward over the display body) ----------
// Covers the band between the pod and the knob. 0 = no sleeve (the printed prototype).
// 1 = sleeve on. It reaches from the adapter's front face to sleeve_gap short of the knob.
use_sleeve   = 1;
sleeve_gap   = 0.8;    // air gap left in front of the turning knob
sleeve_len   = use_sleeve ? band_len - plexi_t - sleeve_gap : 0;   // = 16.24
sleeve_clear = 0.2;    // radial clearance over the display body (raise 0.1 if PPA-CF binds)
sleeve_wall  = 1.6;
sleeve_id    = body_d + 2 * sleeve_clear;          // 46.88
sleeve_od    = sleeve_id + 2 * sleeve_wall;        // 50.08

// ---------- OBD box ----------
buck_size  = [23, 18, 8];   // EY9 buck board incl. inductor: MEASURE after snapping apart
box_clear  = 1.5;           // room around the board for solder joints
box_wall   = 1.6;
box_floor  = 1.6;
box_in     = [buck_size[0] + 2 * box_clear + 4, buck_size[1] + 2 * box_clear, buck_size[2] + 3];
box_out    = [box_in[0] + 2 * box_wall, box_in[1] + 2 * box_wall, box_in[2] + box_floor];
wire_hole  = 6.0;           // slot width, one each end: 4 wires in from the OBD plug, 4 out to the pod
lid_t      = 1.6;
lip_h      = 3.0;
lip_gap    = 0.1;           // close fit; the snap ridges do the holding
// Snap fit: a rounded ridge on each long side of the lid's lip clicks into a groove inside the box wall.
snap_len   = 14;            // ridge length (groove is 2 mm longer)
snap_d     = 1.2;           // ridge diameter; it stands 0.4 mm proud of the lip (0.3 mm past the wall)
snap_in    = 0.2;           // ridge centre sits this far inside the lip face
snap_down  = 1.8;           // ridge centre below the lid's underside
groove_d   = 1.4;           // groove is 0.1 mm bigger all round, so the seated lid isn't under load
pry        = [3, 8, 1.2];   // notch in one end of the box rim, to lever the lid off
ear_w      = 8;             // zip-tie ears for fixing to the harness
tie_slot   = [4.5, 2.2];

// ======================================================================
module at_angle(a, r) { rotate([0, 0, a]) translate([r, 0, 0]) children(); }

module pod() {
  difference() {
    union() {
      difference() {
        hull() {   // shell with chamfered back edge
          translate([0, 0, edge_ch]) cylinder(d = pod_d, h = pod_h - edge_ch);
          cylinder(d = pod_d - 2 * edge_ch, h = edge_ch);
        }
        translate([0, 0, back_t]) cylinder(d = pod_d - 2 * wall, h = pod_h);   // cavity
      }
      // zip-tie bar: a bridge on the floor just inside the cable notch
      rotate([0, 0, cable_a]) translate([pod_d / 2 - wall - 9, 0, back_t]) difference() {
        translate([-2.5, -(cable_w / 2 + 3), 0]) cube([5, cable_w + 6, tie_h + 2]);
        translate([-3, -(cable_w / 2 + 1), -0.01]) cube([6, cable_w + 2, tie_h]);
      }
    }
    translate([0, 0, -0.01]) cylinder(d = plate_d, h = plate_t);      // magnet plate pocket
    for (sx = [-1, 1]) translate([sx * pod_d / 2, 0, side_z])          // side M3 screws
      rotate([0, 90, 0]) cylinder(d = side_hole, h = 8, center = true);
    rotate([0, 0, cable_a])                                            // cable slot, open at the back
      translate([slot_in, -cable_w / 2, -1])
        cube([pod_d / 2 - slot_in + 1, cable_w, use_sleeve ? pod_h + 1 : pod_h + 2]);
  }
}

module sleeve() {   // joined to the pod: thick outer wall below, open tube over the display above
  difference() {
    hull() {
      translate([0, 0, edge_ch]) cylinder(d = sleeve_od, h = pod_h + ring_t + sleeve_len - edge_ch);
      cylinder(d = sleeve_od - 2 * edge_ch, h = edge_ch);
    }
    translate([0, 0, pod_h - 0.01]) cylinder(d = sleeve_id, h = ring_t + sleeve_len + 1);
    translate([0, 0, -1]) cylinder(d = pod_d - 1, h = pod_h + 2);    // keeps the pod's own inside
    translate([0, 0, -0.01]) cylinder(d = plate_d, h = plate_t);
    for (sx = [-1, 1]) translate([sx * pod_d / 2, 0, side_z]) rotate([0, 90, 0]) cylinder(d = side_hole, h = 12, center = true);
    for (sx = [-1, 1]) translate([sx * (sleeve_od / 2 - head_rec_h), 0, side_z]) rotate([0, sx * 90, 0]) cylinder(d = head_rec_d, h = 3);   // flush screw heads
    rotate([0, 0, cable_a]) translate([slot_in, -cable_w / 2, -1])
      cube([sleeve_od / 2, cable_w, pod_h + 1.01]);
  }
}

module adapter() {   // modelled in place: ring on the pod rim, skirt hanging into the pod
  difference() {
    union() {
      translate([0, 0, pod_h]) difference() { cylinder(d = use_sleeve ? ring_od : pod_d, h = ring_t); translate([0, 0, -1]) cylinder(d = ring_id, h = ring_t + 2); }
      translate([0, 0, pod_h - skirt_h]) difference() { cylinder(d = skirt_od, h = skirt_h + 0.01); translate([0, 0, -1]) cylinder(d = skirt_od - 2 * skirt_t, h = skirt_h + 2); }
      for (sx = [-1, 1]) translate([sx * 17.4 - 4, -4, pod_h - skirt_h]) cube([8, 8, skirt_h]);
    }
    for (a = screw_a) at_angle(180 - a, screw_r) {
      translate([0, 0, pod_h - skirt_h - 1]) cylinder(d = 6, h = skirt_h + 1);        // skirt gap for the screw head
      translate([0, 0, pod_h - 1]) cylinder(d = screw_hole, h = ring_t + 2);
      translate([0, 0, pod_h - 0.01]) cylinder(d = head_d, h = head_cb + 0.01);
    }
    for (sx = [-1, 1]) translate([sx * (skirt_od / 2 - ins_depth / 2 + 0.5), 0, side_z])
      rotate([0, 90, 0]) cylinder(d = ins_hole, h = ins_depth + 1, center = true);
    rotate([0, 0, cable_a]) translate([15, -4, pod_h - skirt_h - 1]) cube([10, 8, skirt_h + 1]);
  }
}

module obdbox() {
  difference() {
    union() {
      translate([-box_out[0] / 2, -box_out[1] / 2, 0]) cube(box_out);
      // zip-tie ears on both long sides
      for (s = [-1, 1]) translate([-ear_w / 2, s > 0 ? box_out[1] / 2 - 0.01 : -box_out[1] / 2 - ear_w + 0.01, 0])
        cube([ear_w, ear_w, box_floor + 1]);
    }
    translate([-box_in[0] / 2, -box_in[1] / 2, box_floor]) cube([box_in[0], box_in[1], box_in[2] + 1]);
    // open wire slots, one each end: round bottom at the board height, open to the rim, so the
    // soldered board and its wires drop in from the top. The lid's lip closes the top of each slot.
    for (s = [-1, 1]) translate([s * (box_out[0] / 2), 0, box_floor + buck_size[2] / 2 + 1]) {
      rotate([0, 90, 0]) cylinder(d = wire_hole, h = box_wall * 3, center = true);
      translate([-box_wall * 1.5, -wire_hole / 2, 0]) cube([box_wall * 3, wire_hole, box_out[2]]);
    }
    // tie slots in the ears
    for (s = [-1, 1]) translate([-tie_slot[0] / 2, s * (box_out[1] / 2 + ear_w / 2) - tie_slot[1] / 2, -1])
      cube([tie_slot[0], tie_slot[1], 10]);
    // snap grooves inside the long walls
    for (s = [-1, 1]) translate([0, s * (box_in[1] / 2 - lip_gap - snap_in), box_out[2] - snap_down])
      rotate([0, 90, 0]) cylinder(d = groove_d, h = snap_len + 2, center = true);
    // pry notch in the rim at one end
    translate([box_out[0] / 2 - 0.6 - pry[0] / 2, 0, box_out[2] - pry[2] / 2]) cube([pry[0], pry[1], pry[2] + 0.01], center = true);
  }
  // two low rails so the board sits clear of the floor wiring
  for (s = [-1, 1]) translate([-buck_size[0] / 2, s * (buck_size[1] / 2 - 1) - 0.75, box_floor - 0.01])
    cube([buck_size[0], 1.5, 1.2]);
}

module obdlid() {
  translate([-box_out[0] / 2, -box_out[1] / 2, 0]) cube([box_out[0], box_out[1], lid_t]);
  difference() {
    translate([-(box_in[0] / 2 - lip_gap), -(box_in[1] / 2 - lip_gap), lid_t - 0.01])
      cube([box_in[0] - 2 * lip_gap, box_in[1] - 2 * lip_gap, lip_h]);
    translate([-(box_in[0] / 2 - lip_gap - 1.2), -(box_in[1] / 2 - lip_gap - 1.2), lid_t - 0.1])
      cube([box_in[0] - 2 * lip_gap - 2.4, box_in[1] - 2 * lip_gap - 2.4, lip_h + 1]);
  }
  // snap ridges on the long sides of the lip
  for (s = [-1, 1]) translate([0, s * (box_in[1] / 2 - lip_gap - snap_in), lid_t + snap_down])
    rotate([0, 90, 0]) cylinder(d = snap_d, h = snap_len, center = true);
}

module cableplug() {   // modelled in place in the slot; print standing on its back face
  // One block: fills the slot under the cable from the back face up, and stands ~3 mm into the
  // pod on the inside (where the floor was cut away), with a hole there for a zip tie round the cable.
  w = cable_w - 2 * plug_clear;
  top = pod_h - cable_w / 2;          // level of the cable's centre line
  od = use_sleeve ? sleeve_od : pod_d;
  rotate([0, 0, cable_a]) difference() {
    intersection() {
      translate([slot_in + plug_clear, -w / 2, 0]) cube([od / 2 - slot_in, w, top]);
      hull() {   // same outside and back chamfer as the pod
        translate([0, 0, edge_ch]) cylinder(d = od, h = pod_h - edge_ch);
        cylinder(d = od - 2 * edge_ch, h = edge_ch);
      }
    }
    translate([0, 0, top]) rotate([0, 90, 0]) cylinder(d = cable_w, h = 2 * od, center = true);   // round seat
    translate([slot_in + 0.7, -w, back_t + 1]) cube([tie_hole[0], 2 * w, tie_hole[1]]);           // zip-tie hole
  }
}

// ---------- stand-ins (preview only) ----------
module display_standin() {   // band behind the knob (~23 mm from photos) + turning knob
  bl = band_len - plexi_t;
  color("#2a2d31") cylinder(d = body_d, h = bl);                        // body band (light ring, trim)
  color("#c9ccd1") translate([0, 0, bl]) cylinder(d = disp_d, h = 10); // knurled knob (turns)
  color("#111418") translate([0, 0, disp_h - 1]) cylinder(d = disp_d - 6, h = 1); // glass
}
module boards_standin() {
  color("#2f7d4f") translate([-14, -2, back_t]) cube(can_size);
  color("#2b4f9e") translate([3, 4, back_t]) cube(reg_size);
}
module plate_standin() { color("#222") translate([0, 0, -0.5]) cylinder(d = 40, h = 0.5); }

if (part == "pod") { pod(); if (use_sleeve) sleeve(); }
else if (part == "adapter") adapter();
else if (part == "cableplug") cableplug();
else if (part == "obdbox") obdbox();
else if (part == "obdlid") obdlid();
else if (part == "exploded") {
  color("#d07a2c") pod();
  boards_standin();
  translate([0, 0, -18]) plate_standin();
  color("#5b6270") translate([0, 0, 22]) adapter();
  translate([0, 0, pod_h + ring_t + 44]) display_standin();
} else if (part == "sleeved") {
  color("#2b2b2b") { pod(); sleeve(); }
  translate([0, 0, pod_h + ring_t]) display_standin();
} else {
  color("#d07a2c") pod();
  color("#e0a060") cableplug();
  boards_standin();
  plate_standin();
  color("#5b6270") adapter();
  translate([0, 0, pod_h + ring_t]) display_standin();
  translate([70, 0, 0]) { color("#d07a2c") obdbox(); color("#c9c9c9") translate([0, 0, box_out[2] + 14]) rotate([180, 0, 0]) obdlid(); }
}
