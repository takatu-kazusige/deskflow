/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "platform/MSWindowsMonitorMapper.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <queue>
#include <set>
#include <utility>

namespace deskflow::platform {

namespace {

bool rectsOverlap(const MSWindowsMonitorMapper::Rect &a, const MSWindowsMonitorMapper::Rect &b)
{
  return std::min(a.right, b.right) > std::max(a.left, b.left) &&
         std::min(a.bottom, b.bottom) > std::max(a.top, b.top);
}

bool isImmediatelyLeftOf(const MSWindowsMonitorMapper::Rect &a, const MSWindowsMonitorMapper::Rect &b)
{
  return a.right == b.left && std::min(a.bottom, b.bottom) > std::max(a.top, b.top);
}

bool isImmediatelyAbove(const MSWindowsMonitorMapper::Rect &a, const MSWindowsMonitorMapper::Rect &b)
{
  return a.bottom == b.top && std::min(a.right, b.right) > std::max(a.left, b.left);
}

int32_t mapAxis(int32_t value, int32_t srcStart, int32_t srcLen, int32_t dstStart, int32_t dstLen)
{
  if (dstLen <= 1 || srcLen <= 1) {
    return dstStart;
  }

  const int32_t rel = std::clamp(value - srcStart, 0, srcLen - 1);
  int32_t mapped = 0;
  if (srcLen >= dstLen) {
    mapped = static_cast<int32_t>(
        std::floor((static_cast<double>(rel) + 0.5) * static_cast<double>(dstLen) / static_cast<double>(srcLen))
    );
  } else {
    mapped = static_cast<int32_t>(
        std::llround(static_cast<double>(rel) * static_cast<double>(dstLen - 1) / static_cast<double>(srcLen - 1))
    );
  }

  return dstStart + std::clamp(mapped, 0, dstLen - 1);
}

int64_t squaredDistanceToRect(int32_t x, int32_t y, const MSWindowsMonitorMapper::Rect &r)
{
  const int32_t cx = std::clamp(x, r.left, r.right - 1);
  const int32_t cy = std::clamp(y, r.top, r.bottom - 1);
  const int64_t dx = static_cast<int64_t>(x) - static_cast<int64_t>(cx);
  const int64_t dy = static_cast<int64_t>(y) - static_cast<int64_t>(cy);
  return dx * dx + dy * dy;
}

} // namespace

void MSWindowsMonitorMapper::clear()
{
  m_active = false;
  m_virtualShape = Rect{};
  m_mappings.clear();
}

bool MSWindowsMonitorMapper::rebuild(const std::vector<Rect> &monitors)
{
  clear();

  const size_t n = monitors.size();
  if (n < 2) {
    return false;
  }

  for (size_t i = 0; i < n; ++i) {
    if (!monitors[i].isValid()) {
      return false;
    }
    for (size_t j = i + 1; j < n; ++j) {
      if (rectsOverlap(monitors[i], monitors[j])) {
        return false;
      }
    }
  }

  // Build orthogonal adjacency graph between monitors sharing a positive-length edge.
  struct Edge
  {
    size_t to;
    int32_t dx;
    int32_t dy;
  };
  std::vector<std::vector<Edge>> adj(n);
  for (size_t i = 0; i < n; ++i) {
    for (size_t j = 0; j < n; ++j) {
      if (i == j) {
        continue;
      }
      if (isImmediatelyLeftOf(monitors[i], monitors[j])) {
        adj[i].push_back({j, 1, 0});
        adj[j].push_back({i, -1, 0});
      }
      if (isImmediatelyAbove(monitors[i], monitors[j])) {
        adj[i].push_back({j, 0, 1});
        adj[j].push_back({i, 0, -1});
      }
    }
  }

  // Assign integer grid coordinates (gx, gy) by BFS and verify grid consistency.
  std::vector<bool> visited(n, false);
  std::vector<int32_t> gx(n, 0);
  std::vector<int32_t> gy(n, 0);
  std::queue<size_t> q;
  visited[0] = true;
  q.push(0);

  while (!q.empty()) {
    const size_t u = q.front();
    q.pop();
    for (const auto &e : adj[u]) {
      const int32_t nx = gx[u] + e.dx;
      const int32_t ny = gy[u] + e.dy;
      if (!visited[e.to]) {
        visited[e.to] = true;
        gx[e.to] = nx;
        gy[e.to] = ny;
        q.push(e.to);
      } else if (gx[e.to] != nx || gy[e.to] != ny) {
        // Conflicting adjacency (e.g. T-junction or staggered layout).
        return false;
      }
    }
  }

  // Ensure all monitors belong to a single connected component and occupy unique grid cells.
  int32_t minGx = gx[0];
  int32_t maxGx = gx[0];
  int32_t minGy = gy[0];
  int32_t maxGy = gy[0];
  std::set<std::pair<int32_t, int32_t>> occupied;
  for (size_t i = 0; i < n; ++i) {
    if (!visited[i]) {
      return false;
    }
    if (!occupied.emplace(gx[i], gy[i]).second) {
      return false;
    }
    minGx = std::min(minGx, gx[i]);
    maxGx = std::max(maxGx, gx[i]);
    minGy = std::min(minGy, gy[i]);
    maxGy = std::max(maxGy, gy[i]);
  }

  for (size_t i = 0; i < n; ++i) {
    gx[i] -= minGx;
    gy[i] -= minGy;
  }

  const size_t numCols = static_cast<size_t>(maxGx - minGx + 1);
  const size_t numRows = static_cast<size_t>(maxGy - minGy + 1);

  // Build bipartite graph between row nodes [0..numRows-1] and column nodes [numRows..numRows+numCols-1],
  // where each monitor i is an edge connecting its row and column.
  const size_t numNodes = numRows + numCols;
  struct BipartiteEdge
  {
    size_t to;
    size_t monitorIdx;
  };
  std::vector<std::vector<BipartiteEdge>> bAdj(numNodes);
  std::vector<int32_t> degree(numNodes, 0);
  for (size_t i = 0; i < n; ++i) {
    const size_t rNode = static_cast<size_t>(gy[i]);
    const size_t cNode = numRows + static_cast<size_t>(gx[i]);
    bAdj[rNode].push_back({cNode, i});
    bAdj[cNode].push_back({rNode, i});
    ++degree[rNode];
    ++degree[cNode];
  }

  // Peel degree-1 nodes to isolate any cycles (the 2-core).
  std::vector<bool> inCore(numNodes, true);
  std::queue<size_t> peelQueue;
  for (size_t node = 0; node < numNodes; ++node) {
    if (degree[node] == 1) {
      peelQueue.push(node);
    } else if (degree[node] == 0) {
      inCore[node] = false;
    }
  }

  while (!peelQueue.empty()) {
    const size_t u = peelQueue.front();
    peelQueue.pop();
    if (!inCore[u]) {
      continue;
    }
    inCore[u] = false;
    for (const auto &e : bAdj[u]) {
      if (inCore[e.to]) {
        --degree[e.to];
        if (degree[e.to] == 1) {
          peelQueue.push(e.to);
        }
      }
    }
  }

  std::vector<double> rowH(numRows, 0.0);
  std::vector<double> colW(numCols, 0.0);
  std::vector<bool> rowAssigned(numRows, false);
  std::vector<bool> colAssigned(numCols, false);

  bool hasCoreEdges = false;
  for (size_t i = 0; i < n; ++i) {
    const size_t r = static_cast<size_t>(gy[i]);
    const size_t c = static_cast<size_t>(gx[i]);
    if (inCore[r] && inCore[numRows + c]) {
      hasCoreEdges = true;
      rowH[r] = std::max(rowH[r], static_cast<double>(monitors[i].height()));
      colW[c] = std::max(colW[c], static_cast<double>(monitors[i].width()));
      rowAssigned[r] = true;
      colAssigned[c] = true;
    }
  }

  std::queue<size_t> propQueue;
  if (hasCoreEdges) {
    for (size_t r = 0; r < numRows; ++r) {
      if (rowAssigned[r]) {
        propQueue.push(r);
      }
    }
    for (size_t c = 0; c < numCols; ++c) {
      if (colAssigned[c]) {
        propQueue.push(numRows + c);
      }
    }
  } else {
    // Acyclic layout (1xN, Nx1, L-shape, Z-shape, etc.): seed from monitor 0 and preserve
    // exact aspect ratio across every monitor.
    const size_t r0 = static_cast<size_t>(gy[0]);
    const size_t c0 = static_cast<size_t>(gx[0]);
    rowH[r0] = static_cast<double>(monitors[0].height());
    colW[c0] = static_cast<double>(monitors[0].width());
    rowAssigned[r0] = true;
    colAssigned[c0] = true;
    propQueue.push(r0);
    propQueue.push(numRows + c0);
  }

  // Propagate aspect-ratio-preserving dimensions across all tree branches.
  while (!propQueue.empty()) {
    const size_t node = propQueue.front();
    propQueue.pop();
    const bool isRow = (node < numRows);
    for (const auto &e : bAdj[node]) {
      const auto &mon = monitors[e.monitorIdx];
      if (isRow) {
        const size_t c = e.to - numRows;
        if (!colAssigned[c]) {
          const double scale = rowH[node] / static_cast<double>(mon.height());
          colW[c] = scale * static_cast<double>(mon.width());
          colAssigned[c] = true;
          propQueue.push(e.to);
        }
      } else {
        const size_t r = e.to;
        if (!rowAssigned[r]) {
          const double scale = colW[node - numRows] / static_cast<double>(mon.width());
          rowH[r] = scale * static_cast<double>(mon.height());
          rowAssigned[r] = true;
          propQueue.push(e.to);
        }
      }
    }
  }

  for (size_t r = 0; r < numRows; ++r) {
    if (!rowAssigned[r] || rowH[r] <= 0.0) {
      return false;
    }
  }
  for (size_t c = 0; c < numCols; ++c) {
    if (!colAssigned[c] || colW[c] <= 0.0) {
      return false;
    }
  }

  // Ensure no monitor is downscaled below native resolution (so every real pixel is reachable).
  double minScale = std::numeric_limits<double>::max();
  for (size_t i = 0; i < n; ++i) {
    const double sx = colW[static_cast<size_t>(gx[i])] / static_cast<double>(monitors[i].width());
    const double sy = rowH[static_cast<size_t>(gy[i])] / static_cast<double>(monitors[i].height());
    minScale = std::min(minScale, std::min(sx, sy));
  }
  if (minScale < 1.0 && minScale > 0.0) {
    const double boost = 1.0 / minScale;
    for (double &w : colW) {
      w *= boost;
    }
    for (double &h : rowH) {
      h *= boost;
    }
  }

  // Clamp overall virtual extent to stay safely within 16-bit protocol coordinates.
  double totalW = 0.0;
  for (double w : colW) {
    totalW += w;
  }
  double totalH = 0.0;
  for (double h : rowH) {
    totalH += h;
  }
  const double maxExtent = std::max(totalW, totalH);
  if (maxExtent > static_cast<double>(kMaxVirtualExtent)) {
    const double shrink = static_cast<double>(kMaxVirtualExtent) / maxExtent;
    for (double &w : colW) {
      w *= shrink;
    }
    for (double &h : rowH) {
      h *= shrink;
    }
  }

  std::vector<int32_t> colX(numCols + 1, 0);
  for (size_t c = 0; c < numCols; ++c) {
    const int32_t wInt = std::max<int32_t>(1, static_cast<int32_t>(std::llround(colW[c])));
    colX[c + 1] = colX[c] + wInt;
  }

  std::vector<int32_t> rowY(numRows + 1, 0);
  for (size_t r = 0; r < numRows; ++r) {
    const int32_t hInt = std::max<int32_t>(1, static_cast<int32_t>(std::llround(rowH[r])));
    rowY[r + 1] = rowY[r] + hInt;
  }

  m_mappings.reserve(n);
  for (size_t i = 0; i < n; ++i) {
    const size_t c = static_cast<size_t>(gx[i]);
    const size_t r = static_cast<size_t>(gy[i]);
    MonitorMapping m;
    m.real = monitors[i];
    m.virt = Rect{colX[c], rowY[r], colX[c + 1], rowY[r + 1]};
    m_mappings.push_back(m);
  }

  m_virtualShape = Rect{0, 0, colX[numCols], rowY[numRows]};
  m_active = true;
  return true;
}

MSWindowsMonitorMapper::Point MSWindowsMonitorMapper::virtualToReal(int32_t vx, int32_t vy) const
{
  if (!m_active || m_mappings.empty()) {
    return Point{vx, vy};
  }

  const MonitorMapping *target = nullptr;
  for (const auto &m : m_mappings) {
    if (m.virt.contains(vx, vy)) {
      target = &m;
      break;
    }
  }

  if (target == nullptr) {
    int64_t bestDist = std::numeric_limits<int64_t>::max();
    for (const auto &m : m_mappings) {
      const int64_t d = squaredDistanceToRect(vx, vy, m.virt);
      if (d < bestDist) {
        bestDist = d;
        target = &m;
      }
    }
  }

  const int32_t rx = mapAxis(vx, target->virt.left, target->virt.width(), target->real.left, target->real.width());
  const int32_t ry = mapAxis(vy, target->virt.top, target->virt.height(), target->real.top, target->real.height());
  return Point{rx, ry};
}

MSWindowsMonitorMapper::Point MSWindowsMonitorMapper::realToVirtual(int32_t rx, int32_t ry) const
{
  if (!m_active || m_mappings.empty()) {
    return Point{rx, ry};
  }

  const MonitorMapping *target = nullptr;
  for (const auto &m : m_mappings) {
    if (m.real.contains(rx, ry)) {
      target = &m;
      break;
    }
  }

  if (target == nullptr) {
    int64_t bestDist = std::numeric_limits<int64_t>::max();
    for (const auto &m : m_mappings) {
      const int64_t d = squaredDistanceToRect(rx, ry, m.real);
      if (d < bestDist) {
        bestDist = d;
        target = &m;
      }
    }
  }

  const int32_t vx = mapAxis(rx, target->real.left, target->real.width(), target->virt.left, target->virt.width());
  const int32_t vy = mapAxis(ry, target->real.top, target->real.height(), target->virt.top, target->virt.height());
  return Point{vx, vy};
}

} // namespace deskflow::platform
