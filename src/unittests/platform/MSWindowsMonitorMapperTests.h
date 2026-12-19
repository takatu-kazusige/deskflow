/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include <QTest>

class MSWindowsMonitorMapperTests : public QObject
{
  Q_OBJECT
private Q_SLOTS:
  void singleMonitorIsInactive();
  void horizontalTwoMonitorsMixedRes();
  void verticalTwoMonitorsMixedRes();
  void lShapeThreeMonitors();
  void lShapeWithPortraitMonitor();
  void gridTwoByTwoMismatchedAspect();
  void threeMonitorsHorizontal();
  void roundTripExactness();
  void protocolMaxExtentClamping();
  void fallbackOnUnsupportedLayouts();
  void localMoveInsideMonitorNoWarp();
  void localMoveCrossesUnmatchedEdgeWarps();
  void localMoveCrossesOverlappingEdgeRemapsRelativeY();
  void localMoveIdenticalMonitorsNoWarp();
  void localMoveOuterJumpZoneOnSmallerMonitor();
  void warpPreservesInteriorAvoidsBounceBack();
  void localMoveLShapeCrossingsAndWalls();
};
