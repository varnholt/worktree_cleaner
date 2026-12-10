#include "formatting.h"

#include <array>
#include <format>

namespace Formatting
{

std::string formatSize(uint64_t bytes)
{
   constexpr std::array units = {"B", "KB", "MB", "GB", "TB"};
   constexpr auto step = 1024.0;

   auto value = static_cast<double>(bytes);
   size_t unit = 0;
   while ((value >= step) && (unit + 1 < units.size()))
   {
      value /= step;
      ++unit;
   }

   if (unit == 0)
   {
      return std::format("{} B", bytes);
   }

   return std::format("{:.1f} {}", value, units[unit]);
}

std::string formatAge(const std::optional<std::chrono::system_clock::time_point>& time, std::chrono::system_clock::time_point now)
{
   using namespace std::chrono;

   if (!time.has_value())
   {
      return "?";
   }

   const auto age = now - *time;
   if (age < hours{1})
   {
      return std::format("{} min", duration_cast<minutes>(age).count());
   }

   if (age < days{2})
   {
      return std::format("{} h", duration_cast<hours>(age).count());
   }

   if (age < days{60})
   {
      return std::format("{} d", duration_cast<days>(age).count());
   }

   return std::format("{} mo", duration_cast<months>(age).count());
}

std::string formatCount(int32_t count, const char* singular, const char* plural)
{
   return std::format("{} {}", count, (count == 1) ? singular : plural);
}

}  // namespace Formatting
