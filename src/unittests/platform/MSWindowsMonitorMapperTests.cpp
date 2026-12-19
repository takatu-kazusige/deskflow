/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "MSWindowsMonitorMapperTests.h"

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

QTEST_MAIN(MSWindowsMonitorMapperTests)
