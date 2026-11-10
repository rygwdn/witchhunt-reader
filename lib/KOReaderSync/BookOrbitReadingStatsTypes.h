#pragma once

#include <cstdint>
#include <string>
#include <vector>

struct BookOrbitPageStatEvent {
  uint32_t page = 0;
  uint32_t startTime = 0;
  uint32_t durationSeconds = 0;
  uint32_t totalPages = 0;
};

struct BookOrbitPageStatsBook {
  std::string hash;
  std::vector<BookOrbitPageStatEvent> events;
};
