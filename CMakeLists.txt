cmake_minimum_required(VERSION 3.22)
project(bondcore VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

add_compile_options(-Wall -Wextra -Wpedantic)
set(CMAKE_CXX_FLAGS_RELEASE "-O2 -DNDEBUG")

# --- Boost.Multiprecision (header-only) -------------------------------------
# Resolution order: BOND_CORE_BOOST_INCLUDE cache var, BOOST_ROOT env,
# then system include paths. Boost is header-only for multiprecision.
find_path(BOND_CORE_BOOST_INCLUDE
  NAMES boost/multiprecision/cpp_dec_float.hpp
  HINTS ENV BOOST_ROOT
  PATH_SUFFIXES include
)
if(NOT BOND_CORE_BOOST_INCLUDE)
  message(FATAL_ERROR
    "Boost headers not found. Install libboost-dev (>= 1.74) or set "
    "-DBOND_CORE_BOOST_INCLUDE=/path/to/boost/include")
endif()
message(STATUS "Boost include dir: ${BOND_CORE_BOOST_INCLUDE}")

# --- nlohmann/json (single header, pinned v3.11.3, vendored) -----------------
set(BOND_CORE_JSON_INCLUDE ${CMAKE_CURRENT_SOURCE_DIR}/third_party/json CACHE PATH
    "Directory containing nlohmann/json.hpp (pinned v3.11.3)")
if(NOT EXISTS ${BOND_CORE_JSON_INCLUDE}/nlohmann/json.hpp)
  message(FATAL_ERROR
    "nlohmann/json.hpp not found in ${BOND_CORE_JSON_INCLUDE}. "
    "Run scripts/fetch_deps.sh to vendor the pinned dependency.")
endif()

# --- Core library -------------------------------------------------------------
add_library(bondcore STATIC
  src/date.cpp
  src/calendar.cpp
  src/day_count.cpp
  src/bond.cpp
  src/schedule.cpp
  src/solver.cpp
  src/yield_curve.cpp
  src/pricer.cpp
  src/elasticity.cpp
  src/cache.cpp
  src/batch.cpp
  src/json_io.cpp
)
target_include_directories(bondcore PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}/include
  ${BOND_CORE_BOOST_INCLUDE}
  ${BOND_CORE_JSON_INCLUDE}
)
find_package(Threads REQUIRED)
target_link_libraries(bondcore PUBLIC Threads::Threads)

add_executable(bondcore_cli src/main.cpp)
target_link_libraries(bondcore_cli PRIVATE bondcore)
set_target_properties(bondcore_cli PROPERTIES OUTPUT_NAME bondcore)

add_executable(bondcore_bench benchmarks/benchmarks.cpp)
target_link_libraries(bondcore_bench PRIVATE bondcore)

# --- Tests ---------------------------------------------------------------------
option(BOND_CORE_BUILD_TESTS "Build the test suite" ON)
if(BOND_CORE_BUILD_TESTS)
  include(FetchContent)
  # GoogleTest pinned to v1.14.0; hash verified at fetch time.
  FetchContent_Declare(googletest
    URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.tar.gz
    URL_HASH SHA256=8ad598c73ad796e0d8280b082cebd82a630d73e73cd3c70057938a6501bba5d7
  )
  set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
  FetchContent_MakeAvailable(googletest)

  enable_testing()
  add_executable(bondcore_tests
    tests/test_date.cpp
    tests/test_day_count.cpp
    tests/test_schedule.cpp
    tests/test_pricer.cpp
    tests/test_invariants.cpp
    tests/test_concurrency.cpp
    tests/test_cache.cpp
    tests/test_adversarial.cpp
    tests/test_elasticity.cpp
    tests/test_json_io.cpp
  )
  target_link_libraries(bondcore_tests PRIVATE bondcore GTest::gtest_main)
  include(GoogleTest)
  gtest_discover_tests(bondcore_tests)
endif()
