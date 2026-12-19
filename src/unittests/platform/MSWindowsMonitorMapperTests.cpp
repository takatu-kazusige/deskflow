/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "MSWindowsMonitorMapperTests.h"

#include "base/DirectionTypes.h"
#include "platform/MSWindowsMonitorMapper.h"

#include <cmath>

using deskflow::platform::MSWindowsMonitorMapper;
using Point = MSWindowsMonitorMapper::Point;
using Rect = MSWindowsMonitorMapper::Rect;

void MSWindowsMonitorMapperTests::singleMonitorIsInactive()
{
  MSWindowsMonitorMapper mapper;
  QVERIFY(!mapper.rebuild({Rect{0, 0, 1920, 1080}}));
  QVERIFY(!mapper.isActive());
  QCOMPARE(mapper.virtualToReal(500, 300), (Point{500, 300}));
  QCOMPARE(mapper.realToVirtual(500, 300), (Point{500, 300}));
}

void MSWindowsMonitorMapperTests::horizontalTwoMonitorsMixedRes()
{
  // Left: 1920x1080 at negative X with vertical offset; Right: 3840x2160 at origin.
  MSWindowsMonitorMapper mapper;
  const std::vector<Rect> monitors = {
      Rect{-1920, 500, 0, 1580},
      Rect{0, 0, 3840, 2160},
  };

  QVERIFY(mapper.rebuild(monitors));
  QVERIFY(mapper.isActive());
  // Left monitor scaled 2x uniformly to preserve 16:9 aspect ratio -> 3840x2160.
  QCOMPARE(mapper.virtualShape(), (Rect{0, 0, 7680, 2160}));

  // Crossing the shared vertical edge (vx=3839 vs vx=3840) at top, middle, and bottom.
  QCOMPARE(mapper.virtualToReal(3839, 0), (Point{-1, 500}));
  QCOMPARE(mapper.virtualToReal(3840, 0), (Point{0, 0}));

  QCOMPARE(mapper.virtualToReal(3839, 1080), (Point{-1, 1040}));
  QCOMPARE(mapper.virtualToReal(3840, 1080), (Point{0, 1080}));

  QCOMPARE(mapper.virtualToReal(3839, 2159), (Point{-1, 1579}));
  QCOMPARE(mapper.virtualToReal(3840, 2159), (Point{0, 2159}));

  // Outer edges reach exact real corners.
  QCOMPARE(mapper.virtualToReal(0, 0), (Point{-1920, 500}));
  QCOMPARE(mapper.virtualToReal(7679, 2159), (Point{3839, 2159}));
}

void MSWindowsMonitorMapperTests::verticalTwoMonitorsMixedRes()
{
  // Top: 1920x1080 shifted right; Bottom: 3840x2160 at origin.
  MSWindowsMonitorMapper mapper;
  const std::vector<Rect> monitors = {
      Rect{400, -1080, 2320, 0},
      Rect{0, 0, 3840, 2160},
  };

  QVERIFY(mapper.rebuild(monitors));
  QVERIFY(mapper.isActive());
  QCOMPARE(mapper.virtualShape(), (Rect{0, 0, 3840, 4320}));

  // Crossing the shared horizontal edge (vy=2159 vs vy=2160) at left, center, and right.
  QCOMPARE(mapper.virtualToReal(0, 2159), (Point{400, -1}));
  QCOMPARE(mapper.virtualToReal(0, 2160), (Point{0, 0}));

  QCOMPARE(mapper.virtualToReal(3839, 2159), (Point{2319, -1}));
  QCOMPARE(mapper.virtualToReal(3839, 2160), (Point{3839, 0}));
}

void MSWindowsMonitorMapperTests::lShapeThreeMonitors()
{
  // L-shape: A (1920x1080) above B (3840x2160), C (1920x1080) right of B.
  MSWindowsMonitorMapper mapper;
  const std::vector<Rect> monitors = {
      Rect{0, -1080, 1920, 0},    // A: top-left
      Rect{0, 0, 3840, 2160},     // B: bottom-left
      Rect{3840, 500, 5760, 1580} // C: bottom-right
  };

  QVERIFY(mapper.rebuild(monitors));
  QVERIFY(mapper.isActive());
  QCOMPARE(mapper.virtualShape(), (Rect{0, 0, 7680, 4320}));

  const auto &m = mapper.mappings();
  QCOMPARE(m.size(), size_t{3});
  // A-B shared horizontal edge aligns exactly.
  QCOMPARE(m[0].virt.left, m[1].virt.left);
  QCOMPARE(m[0].virt.right, m[1].virt.right);
  QCOMPARE(m[0].virt.bottom, m[1].virt.top);
  // B-C shared vertical edge aligns exactly.
  QCOMPARE(m[1].virt.top, m[2].virt.top);
  QCOMPARE(m[1].virt.bottom, m[2].virt.bottom);
  QCOMPARE(m[1].virt.right, m[2].virt.left);

  // Seamless crossing A <-> B near right edge and B <-> C near bottom edge.
  QCOMPARE(mapper.virtualToReal(3839, 2159), (Point{1919, -1}));
  QCOMPARE(mapper.virtualToReal(3839, 2160), (Point{3839, 0}));
  QCOMPARE(mapper.virtualToReal(3839, 4319), (Point{3839, 2159}));
  QCOMPARE(mapper.virtualToReal(3840, 4319), (Point{3840, 1579}));

  // Empty top-right corner clamps cleanly to the nearest monitor edge.
  const Point nearA = mapper.virtualToReal(3900, 1000);
  QCOMPARE(nearA.x, 1919);
  QVERIFY(nearA.y >= -1080 && nearA.y < 0);

  const Point nearC = mapper.virtualToReal(5000, 2100);
  QCOMPARE(nearC.y, 500);
  QVERIFY(nearC.x >= 3840 && nearC.x < 5760);
}

void MSWindowsMonitorMapperTests::lShapeWithPortraitMonitor()
{
  // Portrait A (1080x1920) above B (3840x2160), C (1920x1080) right of B.
  MSWindowsMonitorMapper mapper;
  const std::vector<Rect> monitors = {
      Rect{0, -1920, 1080, 0},
      Rect{0, 0, 3840, 2160},
      Rect{3840, 0, 5760, 1080},
  };

  QVERIFY(mapper.rebuild(monitors));
  QVERIFY(mapper.isActive());

  const auto &m = mapper.mappings();
  // Verify aspect ratio preservation for A (width 3840 -> height ~6827).
  const double realAspectA = static_cast<double>(m[0].real.width()) / m[0].real.height();
  const double virtAspectA = static_cast<double>(m[0].virt.width()) / m[0].virt.height();
  QVERIFY(std::abs(realAspectA - virtAspectA) < 0.002);

  // Verify shared edges align.
  QCOMPARE(m[0].virt.width(), m[1].virt.width());
  QCOMPARE(m[1].virt.height(), m[2].virt.height());
}

void MSWindowsMonitorMapperTests::gridTwoByTwoMismatchedAspect()
{
  // 2x2 cycle with mismatched aspect ratios: must converge without diverging and align all shared edges.
  MSWindowsMonitorMapper mapper;
  const std::vector<Rect> cleanGrid = {
      Rect{0, 0, 1920, 1080},       // top-left (16:9)
      Rect{1920, 0, 3840, 1080},    // top-right (16:9)
      Rect{0, 1080, 1920, 2280},    // bottom-left (16:10, 1920x1200)
      Rect{1920, 1080, 3840, 2160}, // bottom-right (16:9, 1920x1080)
  };

  QVERIFY(mapper.rebuild(cleanGrid));
  QVERIFY(mapper.isActive());
  QCOMPARE(mapper.virtualShape(), (Rect{0, 0, 3840, 2280}));

  const auto &m = mapper.mappings();
  QCOMPARE(m[0].virt.right, m[1].virt.left);
  QCOMPARE(m[2].virt.right, m[3].virt.left);
  QCOMPARE(m[0].virt.bottom, m[2].virt.top);
  QCOMPARE(m[1].virt.bottom, m[3].virt.top);
  QCOMPARE(m[2].virt.height(), m[3].virt.height());
}

void MSWindowsMonitorMapperTests::threeMonitorsHorizontal()
{
  MSWindowsMonitorMapper mapper;
  const std::vector<Rect> monitors = {
      Rect{-1280, 200, 0, 920},    // 1280x720
      Rect{0, 0, 2560, 1440},      // 2560x1440
      Rect{2560, 100, 4480, 1180}, // 1920x1080
  };

  QVERIFY(mapper.rebuild(monitors));
  QVERIFY(mapper.isActive());
  // All three 16:9 monitors align to height 1440 -> each 2560x1440, total 7680x1440.
  QCOMPARE(mapper.virtualShape(), (Rect{0, 0, 7680, 1440}));
}

void MSWindowsMonitorMapperTests::roundTripExactness()
{
  MSWindowsMonitorMapper mapper;
  const std::vector<Rect> monitors = {
      Rect{-1920, 300, 0, 1380},
      Rect{0, 0, 3840, 2160},
  };
  QVERIFY(mapper.rebuild(monitors));

  for (const auto &mon : monitors) {
    // Check corners and sampled interior/border coordinates for exact real->virtual->real round-trip.
    const int32_t xs[] = {mon.left, mon.left + 1, mon.left + mon.width() / 2, mon.right - 2, mon.right - 1};
    const int32_t ys[] = {mon.top, mon.top + 1, mon.top + mon.height() / 2, mon.bottom - 2, mon.bottom - 1};
    for (int32_t rx : xs) {
      for (int32_t ry : ys) {
        const Point vp = mapper.realToVirtual(rx, ry);
        const Point rp = mapper.virtualToReal(vp.x, vp.y);
        QCOMPARE(rp, (Point{rx, ry}));
      }
    }
  }
}

void MSWindowsMonitorMapperTests::protocolMaxExtentClamping()
{
  // Huge monitors whose aligned virtual width would exceed 30000 must clamp safely within int16_t.
  MSWindowsMonitorMapper mapper;
  const std::vector<Rect> monitors = {
      Rect{0, 0, 20000, 10000},
      Rect{20000, 0, 40000, 10000},
  };

  QVERIFY(mapper.rebuild(monitors));
  QVERIFY(mapper.isActive());
  const Rect vs = mapper.virtualShape();
  QVERIFY(vs.width() <= MSWindowsMonitorMapper::kMaxVirtualExtent + 2);
  QVERIFY(vs.height() <= MSWindowsMonitorMapper::kMaxVirtualExtent + 2);

  // Endpoints must still map to exact real endpoints even under global downscale.
  QCOMPARE(mapper.virtualToReal(0, 0), (Point{0, 0}));
  QCOMPARE(mapper.virtualToReal(vs.right - 1, vs.bottom - 1), (Point{39999, 9999}));
}

void MSWindowsMonitorMapperTests::fallbackOnUnsupportedLayouts()
{
  MSWindowsMonitorMapper mapper;

  // 1. T-junction: one wide top monitor touching two side-by-side monitors below.
  QVERIFY(!mapper.rebuild({
      Rect{0, -1080, 3840, 0},
      Rect{0, 0, 1920, 1080},
      Rect{1920, 0, 3840, 1080},
  }));
  QVERIFY(!mapper.isActive());

  // 2. Overlapping monitors.
  QVERIFY(!mapper.rebuild({
      Rect{0, 0, 1920, 1080},
      Rect{1000, 0, 2920, 1080},
  }));
  QVERIFY(!mapper.isActive());

  // 3. Disconnected monitors (gap between them).
  QVERIFY(!mapper.rebuild({
      Rect{0, 0, 1920, 1080},
      Rect{2000, 0, 3920, 1080},
  }));
  QVERIFY(!mapper.isActive());

  // 4. Corner-only touch (zero shared edge length).
  QVERIFY(!mapper.rebuild({
      Rect{0, 0, 1920, 1080},
      Rect{1920, 1080, 3840, 2160},
  }));
  QVERIFY(!mapper.isActive());
}

void MSWindowsMonitorMapperTests::localMoveInsideMonitorNoWarp()
{
  MSWindowsMonitorMapper mapper;
  QVERIFY(mapper.rebuild({
      Rect{-1920, 500, 0, 1580},
      Rect{0, 0, 3840, 2160},
  }));

  const auto res = mapper.handleLocalMove(true, 100, 500, 110, 520, 0, 1);
  QVERIFY(!res.warp);
  QVERIFY(!res.eat);
  QCOMPARE(res.realPos, (Point{110, 520}));
  QCOMPARE(res.virtualPos, (Point{3840 + 110, 520}));
}

void MSWindowsMonitorMapperTests::localMoveCrossesUnmatchedEdgeWarps()
{
  // Left: 1920x1080 at (-1920, 500..1580), Right: 3840x2160 at (0, 0..2160).
  MSWindowsMonitorMapper mapper;
  QVERIFY(mapper.rebuild({
      Rect{-1920, 500, 0, 1580},
      Rect{0, 0, 3840, 2160},
  }));

  // Crossing left from the bottom half of 4K (y=1800, unmatched dead edge in Windows) into FHD.
  // Relative Y on 4K: 1800/2160 = 5/6 -> on FHD (500..1580): 500 + 900 = 1400.
  const auto resLeft = mapper.handleLocalMove(true, 2, 1800, -3, 1800, 0, 1);
  QVERIFY(resLeft.warp);
  QVERIFY(resLeft.eat);
  QCOMPARE(resLeft.realPos.x, -3);
  QVERIFY(std::abs(resLeft.realPos.y - 1400) <= 1);
  QVERIFY(resLeft.realPos.y >= 500 && resLeft.realPos.y < 1580);

  // Crossing right from FHD bottom edge (y=1579) into 4K bottom edge (y=2159).
  const auto resRight = mapper.handleLocalMove(true, -2, 1579, 4, 1579, 0, 1);
  QVERIFY(resRight.warp);
  QVERIFY(resRight.eat);
  QCOMPARE(resRight.realPos.x, 4);
  QCOMPARE(resRight.realPos.y, 2159);
}

void MSWindowsMonitorMapperTests::localMoveCrossesOverlappingEdgeRemapsRelativeY()
{
  // Top-aligned FHD (0..1080) on left, 4K (0..2160) on right.
  // Even at y=1000 (which overlaps both monitors in Windows), 4K y=1000 (~46.3%) must remap to FHD y~500!
  MSWindowsMonitorMapper mapper;
  QVERIFY(mapper.rebuild({
      Rect{-1920, 0, 0, 1080},
      Rect{0, 0, 3840, 2160},
  }));

  const auto res = mapper.handleLocalMove(true, 1, 1000, -2, 1000, 0, 1);
  QVERIFY(res.warp);
  QVERIFY(res.eat);
  QCOMPARE(res.realPos.x, -2);
  QVERIFY(std::abs(res.realPos.y - 500) <= 1);
}

void MSWindowsMonitorMapperTests::localMoveIdenticalMonitorsNoWarp()
{
  // Two identical monitors aligned with zero offset: Windows already lands on the exact target pixel.
  MSWindowsMonitorMapper mapper;
  QVERIFY(mapper.rebuild({
      Rect{0, 0, 1920, 1080},
      Rect{1920, 0, 3840, 1080},
  }));

  const auto res = mapper.handleLocalMove(true, 1918, 540, 1923, 540, 0, 1);
  QVERIFY(!res.warp);
  QVERIFY(!res.eat);
  QCOMPARE(res.realPos, (Point{1923, 540}));
  QCOMPARE(res.virtualPos, (Point{1923, 540}));
}

void MSWindowsMonitorMapperTests::localMoveOuterJumpZoneOnSmallerMonitor()
{
  // Left FHD at (-1920, 500..1580) next to Right 4K at (0, 0..2160).
  // Top of FHD (real y=500) and bottom of FHD (real y=1579) are inside the raw bounding box,
  // but in virtual space they map to vy=0 and vy=2159 and must trigger Top/Bottom jump zones!
  MSWindowsMonitorMapper mapper;
  QVERIFY(mapper.rebuild({
      Rect{-1920, 500, 0, 1580},
      Rect{0, 0, 3840, 2160},
  }));

  const uint32_t allSides = static_cast<uint32_t>(DirectionMask::LeftMask) |
                            static_cast<uint32_t>(DirectionMask::RightMask) |
                            static_cast<uint32_t>(DirectionMask::TopMask) |
                            static_cast<uint32_t>(DirectionMask::BottomMask);

  // Touching top edge of smaller monitor (inside monitor -> eaten in jump zone).
  const auto topRes = mapper.handleLocalMove(true, -500, 505, -500, 500, allSides, 1);
  QVERIFY(!topRes.warp);
  QVERIFY(topRes.eat);
  QCOMPARE(topRes.virtualPos.y, 0);

  // Touching bottom edge of smaller monitor.
  const auto botRes = mapper.handleLocalMove(true, -500, 1570, -500, 1579, allSides, 1);
  QVERIFY(!botRes.warp);
  QVERIFY(botRes.eat);
  QCOMPARE(botRes.virtualPos.y, 2159);

  // Overshooting past top edge of smaller monitor -> bogus (eat=false) but still reports vy=0.
  const auto overTop = mapper.handleLocalMove(true, -500, 502, -500, 495, allSides, 1);
  QVERIFY(!overTop.warp);
  QVERIFY(!overTop.eat);
  QCOMPARE(overTop.realPos, (Point{-500, 500}));
  QCOMPARE(overTop.virtualPos.y, 0);
}

void MSWindowsMonitorMapperTests::warpPreservesInteriorAvoidsBounceBack()
{
  // Left FHD (2x scaled), Right 4K (1x), plus portrait test (3.55x) to verify zero bounce-back.
  MSWindowsMonitorMapper mapper;
  QVERIFY(mapper.rebuild({
      Rect{-1920, 500, 0, 1580},
      Rect{0, 0, 3840, 2160},
  }));

  // Returning from a Left client PC: Server::avoidJumpZone places virtual x at 0 + 1 = 1.
  const Point realLeft = mapper.virtualToRealForWarp(1, 1080, 1);
  QCOMPARE(realLeft.x, -1919);
  QVERIFY(mapper.realToVirtual(realLeft.x, realLeft.y).x >= 1);

  // Returning from a Top client PC into the 2x-scaled Left monitor: virtual y = 1.
  const Point realTop = mapper.virtualToRealForWarp(1000, 1, 1);
  QCOMPARE(realTop.y, 501);
  QVERIFY(mapper.realToVirtual(realTop.x, realTop.y).y >= 1);

  // Returning from a Bottom client PC into the 2x-scaled Left monitor: virtual y = 2158.
  const Point realBottom = mapper.virtualToRealForWarp(1000, 2158, 1);
  QCOMPARE(realBottom.y, 1578);
  QVERIFY(mapper.realToVirtual(realBottom.x, realBottom.y).y <= 2158);
}

void MSWindowsMonitorMapperTests::localMoveLShapeCrossingsAndWalls()
{
  // L-shape: A (1920x1080) above B (3840x2160), C (1920x1080) right of B.
  MSWindowsMonitorMapper mapper;
  QVERIFY(mapper.rebuild({
      Rect{0, -1080, 1920, 0},
      Rect{0, 0, 3840, 2160},
      Rect{3840, 500, 5760, 1580},
  }));

  // Crossing upward from B's right half (x=3000, unmatched in Windows) into A.
  const auto bToA = mapper.handleLocalMove(true, 3000, 2, 3000, -3, 0, 1);
  QVERIFY(bToA.warp);
  QVERIFY(bToA.eat);
  QCOMPARE(bToA.realPos.y, -3);
  QVERIFY(std::abs(bToA.realPos.x - 1500) <= 1);

  // Crossing rightward from A into the empty top-right corner: no neighbor -> wall clamp on A's right edge.
  const auto aWall = mapper.handleLocalMove(true, 1915, -500, 1925, -500, 0, 1);
  QVERIFY(!aWall.warp);
  QVERIFY(!aWall.eat);
  QCOMPARE(aWall.realPos, (Point{1919, -500}));
}

QTEST_MAIN(MSWindowsMonitorMapperTests)
