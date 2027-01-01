// ============================================================
//  赛博鱼缸 · “饲料”组件（OpenSCAD，3D 打印）
// ------------------------------------------------------------
//  一颗 Ø22mm 的“饲料颗粒”小圆饼，底面藏一颗 Ø6x2mm 钕磁铁。
//  用法：用它的磁铁面轻敲鱼缸底座上霍尔传感器的位置，磁铁靠近/离开
//  形成的磁场脉冲被识别为“一次喂食敲击”，鱼缸随即播放喂鱼动画。
//
//  打印：PLA / PETG，0.2mm 层高，平放、无需支撑。
//  组装：把 Ø6x2mm 钕磁铁从底孔压入（可点一滴 502），底面贴一层薄胶带防脱。
//  没有 3D 打印机：用瓶盖 / 塑料药片盒 + 双面胶把磁铁粘在底部，一样能用。
// ============================================================
$fn = 72;

disc_d      = 22;    // 圆饼直径 mm
disc_h      = 6;     // 圆饼厚度 mm
edge_cham   = 0.8;   // 边缘倒角 mm
pocket_d    = 6.3;   // 磁铁仓直径（6mm 磁铁 + 0.3mm 胶隙）
pocket_h    = 2.3;   // 磁铁仓深度（2mm 磁铁 + 0.3mm 胶）
dot_r       = 1.7;   // 顶面“饲料颗粒”凹点半径
dot_depth   = 0.6;   // 凹点深度
dot_ring_r  = 6.0;   // 外圈凹点所在的半径

// 带倒角的圆饼（旋转体轮廓，避免 minkowski 的开销）
module pellet_disc() {
  rotate_extrude(angle = 360)
    polygon(points = [
      [0, 0],
      [disc_d / 2, 0],
      [disc_d / 2, disc_h - edge_cham],
      [disc_d / 2 - edge_cham, disc_h],
      [0, disc_h]
    ]);
}

// 顶面“饲料颗粒”凹点：球心放在 disc_h + dot_r - dot_depth 处，
// 球体只切入顶面 dot_depth 深
module dimples() {
  cz = disc_h + dot_r - dot_depth;
  translate([0, 0, cz]) sphere(r = dot_r);
  for (a = [0:60:300])
    translate([dot_ring_r * cos(a), dot_ring_r * sin(a), cz]) sphere(r = dot_r * 0.82);
}

difference() {
  pellet_disc();
  // 底部磁铁仓
  translate([0, 0, -0.05]) cylinder(d = pocket_d, h = pocket_h + 0.05);
  // 顶面颗粒凹点
  dimples();
}

// 可选：给磁铁仓加一圈“计数刻度”环，方便打印后一眼认出哪面是磁铁面 ——
// 可在顶面外缘加 1 道 0.4mm 深的环形凹槽：
// translate([0,0,disc_h-0.4]) difference(){ cylinder(d=disc_d-2.4,h=0.41); cylinder(d=disc_d-3.4,h=0.42); }
