#pragma once

#include <span>
#include <vector>

/// \brief an axis-aligned rectangle in screen units.
struct TreemapRectangle
{
   float _x = 0.0f;
   float _y = 0.0f;
   float _width = 0.0f;
   float _height = 0.0f;
};

/// \brief splits an area into rectangles whose areas match the weights, keeping them as close to square as possible.
/// Uses the squarified treemap layout of Bruls, Huizing and van Wijk.
/// \param weights positive weights, sorted from largest to smallest.
/// \return one rectangle per weight, in the same order.
std::vector<TreemapRectangle> layoutTreemap(std::span<const double> weights, const TreemapRectangle& area);
