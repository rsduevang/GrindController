// REVISION B SPACE STUDY ONLY. No printable housing/mount/PCB geometry.
// mm; +Y toward grinder. Covers removed. Match build_preview.py top view.
$fn=40;
// Whole study mirrored: water LEFT of coffee, with dock on facing walls.
mirror([1,0,0]) study();
module study(){
module box_at(x,y,w,d,h,z=3){translate([x-w/2,y-d/2,z])cube([w,d,h]);}
module floor_box(x,y,w,d){
 color([0.78,0.84,0.89]) box_at(x,y,w,d,3,0);
 color([0.78,0.84,0.89,0.25]) difference(){
  box_at(x,y,w,d,18.7);box_at(x,y,w-4.8,d-4.8,19,3);
 }
}
floor_box(0,0,120,120);floor_box(0,-94,120,68);floor_box(139,0,150,150);
color("silver")for(x=[0,139])box_at(x,0,80,12.7,12.7,6);
// Provisional radio/carrier envelopes, not actual socket or drill geometry.
color("skyblue"){box_at(-18,37,62,26,10);box_at(181,51,18,22.52,10);}
color("plum"){box_at(39,-30,26,40,5);box_at(94,48,26,40,5);}
// Supplier-size battery pouches; installation clearance not yet included.
color("wheat"){box_at(-20,-96,51,30.8,5.5);box_at(139,-43,51,30.8,5.5);}
color("palegreen"){
 box_at(39,-102,16.5,28,5);box_at(139,48,16.5,28,5);
 box_at(-37,-34,29,27,6);box_at(187,-21,29,27,6);
}
// OLED/encoder/button area, exact PCB layout unverified.
color("turquoise")box_at(0,-64,108,10,12);
// Rocker zones only: not selected part cutouts.
color("salmon"){box_at(-63,-94,6,20,10);box_at(217,-43,6,20,10);}
// Dock features on fixed walls; no moving-plate contact.
color("palevioletred"){
 for(y=[-35,35])for(x=[59.5,64.5])translate([x,y,9])sphere(d=5);
 box_at(62,20,6,10,8);
}
// Rear attachment zone. No pins/holes invented.
color([1,0.4,0.1,0.4])box_at(0,65,90,10,12);
}
