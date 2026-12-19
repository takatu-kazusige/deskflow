/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include <cstdint>
#include <vector>

namespace deskflow::platform {

/**
 * @brief Maps between real multi-monitor pixel coordinates and an edge-aligned virtual coordinate space.
 *
 * When multiple monitors of different resolutions or vertical/horizontal offsets are arranged in a
 * grid-compatible layout (horizontal chain, vertical chain, L-shape, 2x2 grid, etc.), adjacent
 * monitors are aligned in virtual space so shared edges have identical length and position.
 * Unconstrained axes preserve each monitor's aspect ratio.
 */
class MSWindowsMonitorMapper
{
public:
  struct Rect
  {
    int32_t left = 0;
    int32_t top = 0;
    int32_t right = 0;
    int32_t bottom = 0;

    int32_t width() const
    {
      return right - left;
    }

    int32_t height() const
    {
      return bottom - top;
    }

    bool isValid() const
    {
      return right > left && bottom > top;
    }

    bool contains(int32_t x, int32_t y) const
    {
      return x >= left && x < right && y >= top && y < bottom;
    }

    bool operator==(const Rect &other) const = default;
  };

  struct Point
  {
    int32_t x = 0;
    int32_t y = 0;

    bool operator==(const Point &other) const = default;
  };

  struct MonitorMapping
  {
    Rect real;
    Rect virt;
    int32_t leftNeighbor = -1;
    int32_t rightNeighbor = -1;
    int32_t topNeighbor = -1;
    int32_t bottomNeighbor = -1;
  };

  struct LocalMoveResult
  {
    bool warp = false;
    bool eat = false;
    Point realPos{};
    Point virtualPos{};
  };

  /**
   * @brief Protocol coordinate upper bound (DINF/DMMV use signed 16-bit integers).
   */
  static constexpr int32_t kMaxVirtualExtent = 30000;

  /**
   * @brief Rebuilds the virtual coordinate mapping from the given real monitor rectangles.
   *
   * If fewer than two monitors are provided, or if the layout cannot be consistently aligned
   * on an orthogonal grid (e.g. overlapping monitors or T-junctions), mapping is deactivated
   * and coordinates pass through unchanged.
   *
   * @return true if edge-aligned mapping is active, false if inactive / fallback.
   */
  bool rebuild(const std::vector<Rect> &monitors);

  /**
   * @brief Clears any active mapping.
   */
  void clear();

  /**
   * @brief Returns true when edge-aligned virtual mapping is active.
   */
  bool isActive() const
  {
    return m_active;
  }

  /**
   * @brief Returns the virtual bounding box (valid only when isActive() is true).
   */
  Rect virtualShape() const
  {
    return m_virtualShape;
  }

  /**
   * @brief Returns the per-monitor real-to-virtual mappings (for inspection / testing).
   */
  const std::vector<MonitorMapping> &mappings() const
  {
    return m_mappings;
  }

  /**
   * @brief Converts a virtual coordinate received from the server into real Windows coordinates.
   *
   * If (vx, vy) falls in an empty region of a non-rectangular layout (e.g. the empty corner of an
   * L-shape), it is clamped to the nearest monitor edge in virtual space before converting.
   */
  Point virtualToReal(int32_t vx, int32_t vy) const;

  /**
   * @brief Converts a real Windows coordinate into the virtual coordinate space.
   */
  Point realToVirtual(int32_t rx, int32_t ry) const;

  /**
   * @brief Converts a virtual coordinate into real coordinates for primary-computer entry warps.
   *
   * Preserves interior separation from active virtual jump zones so returning from a client
   * computer onto a scaled monitor never rounds onto the outer edge pixel and bounces back.
   */
  Point virtualToRealForWarp(int32_t vx, int32_t vy, int32_t zoneSize = 1) const;

  /**
   * @brief Evaluates a raw local mouse move on the primary computer against monitor boundaries.
   *
   * When the candidate position crosses out of the previous monitor across a shared edge,
   * computes the edge-aligned destination on the adjacent monitor and sets warp=true if the
   * cursor must be repositioned. Also returns the mapped virtual coordinate and whether the
   * raw hook event should be eaten.
   */
  LocalMoveResult handleLocalMove(
      bool hasPrevReal, int32_t prevRealX, int32_t prevRealY, int32_t candRealX, int32_t candRealY,
      uint32_t activeZoneSides, int32_t zoneSize
  ) const;

private:
  bool m_active = false;
  Rect m_virtualShape{};
  std::vector<MonitorMapping> m_mappings;
};

} // namespace deskflow::platform
