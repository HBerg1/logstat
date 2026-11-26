include(FetchContent)
# GoogleTest v1.18.0 (dernière version stable vérifiée le 26/11/2026), fixée par commit.
FetchContent_Declare(googletest
  URL https://github.com/google/googletest/archive/063de7e9578f82b369302001269680b4b1553359.tar.gz)
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

add_executable(logstat_tests
  test_version.cpp test_line_parser.cpp test_stats.cpp test_chunker.cpp test_file_source.cpp
  test_analyzer.cpp test_report.cpp test_cli.cpp test_loggen.cpp)
target_include_directories(logstat_tests PRIVATE .)
target_link_libraries(logstat_tests PRIVATE logstat_core loggen_core GTest::gtest_main)
# TSan refuse l'ASLR par défaut des noyaux récents (WSL2, runners CI) :
# on lance les tests avec ASLR désactivé pour ce processus seulement (voir docs/ERRORS.md E2).
if(LOGSTAT_SANITIZE STREQUAL "thread")
  set_target_properties(logstat_tests PROPERTIES CROSSCOMPILING_EMULATOR "setarch;-R")
endif()
include(GoogleTest)
gtest_discover_tests(logstat_tests)
