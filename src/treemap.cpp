#include "treemap.h"

#include <algorithm>
#include <limits>
#include <numeric>

namespace
{
// how far the most elongated rectangle of a row is from a square, for a row laid along a side of the given length
double worstAspectRatio(std::span<const double> row_areas, double side)
{
   const auto sum = std::accumulate(row_areas.begin(), row_areas.end(), 0.0);
   const auto [smallest, largest] = std::ranges::minmax(row_areas);
   const auto side_squared = side * side;
   const auto sum_squared = sum * sum;
   return std::max((side_squared * largest) / sum_squared, sum_squared / (side_squared * smallest));
}

// places a row of areas along the shorter side of the free area and returns what is left of it
TreemapRectangle placeRow(std::span<const double> row_areas, const TreemapRectangle& free, std::span<TreemapRectangle> output)
{
   const auto sum = std::accumulate(row_areas.begin(), row_areas.end(), 0.0);
   const auto lay_vertically = free._width >= free._height;
   const auto side = lay_vertically ? free._height : free._width;
   const auto thickness = static_cast<float>(sum / side);

   auto offset = 0.0f;
   for (auto index = 0u; index < row_areas.size(); ++index)
   {
      const auto length = static_cast<float>(row_areas[index] / thickness);
      output[index] = lay_vertically ? TreemapRectangle{free._x, free._y + offset, thickness, length}
                                     : TreemapRectangle{free._x + offset, free._y, length, thickness};
      offset += length;
   }

   if (lay_vertically)
   {
      return {free._x + thickness, free._y, std::max(0.0f, free._width - thickness), free._height};
   }

   return {free._x, free._y + thickness, free._width, std::max(0.0f, free._height - thickness)};
}
}  // namespace

std::vector<TreemapRectangle> layoutTreemap(std::span<const double> weights, const TreemapRectangle& area)
{
   std::vector<TreemapRectangle> rectangles(weights.size());
   const auto total_weight = std::accumulate(weights.begin(), weights.end(), 0.0);
   if ((total_weight <= 0.0) || (area._width <= 0.0f) || (area._height <= 0.0f))
   {
      return rectangles;
   }

   const auto scale = (static_cast<double>(area._width) * area._height) / total_weight;
   std::vector<double> areas(weights.size());
   std::ranges::transform(weights, areas.begin(), [scale](double weight) { return weight * scale; });

   auto free = area;
   size_t row_start = 0;
   while (row_start < areas.size())
   {
      const auto side = static_cast<double>(std::min(free._width, free._height));
      if (side <= 0.0)
      {
         break;
      }

      auto row_end = row_start + 1;
      auto worst = worstAspectRatio(std::span{areas}.subspan(row_start, 1), side);

      // grow the row while that makes its rectangles squarer
      while (row_end < areas.size())
      {
         const auto candidate = worstAspectRatio(std::span{areas}.subspan(row_start, row_end + 1 - row_start), side);
         if (candidate > worst)
         {
            break;
         }

         worst = candidate;
         ++row_end;
      }

      const auto row = std::span{areas}.subspan(row_start, row_end - row_start);
      free = placeRow(row, free, std::span{rectangles}.subspan(row_start, row.size()));
      row_start = row_end;
   }

   return rectangles;
}
