add_executable(BookOrbitReadingStatsOutboxTest
  BookOrbitReadingStatsOutboxTest.cpp
  ${REPO_ROOT}/src/BookOrbitReadingStatsOutbox.cpp
  ${REPO_ROOT}/src/ReadingStatsSlotFile.cpp
  ${REPO_ROOT}/src/util/AsciiParse.cpp
)
target_include_directories(BookOrbitReadingStatsOutboxTest PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}
  ${REPO_ROOT}/test/shims
  ${REPO_ROOT}/src
  ${REPO_ROOT}/lib/hal
  ${REPO_ROOT}/lib/FsHelpers
  ${REPO_ROOT}/lib/KOReaderSync
)
target_link_libraries(BookOrbitReadingStatsOutboxTest PRIVATE
  crosspoint_test_common
  GTest::gtest_main
)
gtest_discover_tests(BookOrbitReadingStatsOutboxTest)
