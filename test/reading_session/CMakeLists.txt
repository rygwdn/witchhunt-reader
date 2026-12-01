add_executable(ReadingSessionTrackerTest
  ReadingSessionTrackerTest.cpp
  ${REPO_ROOT}/src/ReadingSessionTracker.cpp
  ${REPO_ROOT}/src/BookOrbitReadingStatsOutbox.cpp
  ${REPO_ROOT}/src/ReadingStatsSlotFile.cpp
  ${REPO_ROOT}/src/util/AsciiParse.cpp
)

target_include_directories(ReadingSessionTrackerTest PRIVATE
  ${REPO_ROOT}/test/bookorbit_reading_stats
  ${REPO_ROOT}/lib/KOReaderSync
  ${REPO_ROOT}/src
  ${REPO_ROOT}/test/shims
  ${REPO_ROOT}/lib/hal
  ${REPO_ROOT}/lib/Logging
  ${REPO_ROOT}/lib/JsonParser
  ${REPO_ROOT}/lib/Memory
  ${REPO_ROOT}/lib/FsHelpers
)

target_link_libraries(ReadingSessionTrackerTest PRIVATE
  crosspoint_test_common
  GTest::gtest_main
)

gtest_discover_tests(ReadingSessionTrackerTest)
