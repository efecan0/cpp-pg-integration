cmake_minimum_required(VERSION 3.20)

project(libpq_cpp VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(LIBPQ_CPP_BUILD_EXAMPLES "Build example binaries" ON)
option(LIBPQ_CPP_BUILD_TESTS "Build integration tests" ON)

find_package(PostgreSQL REQUIRED)

add_library(libpq_cpp STATIC
  src/db/pg.cpp
)

add_library(libpq_cpp::libpq_cpp ALIAS libpq_cpp)

target_include_directories(libpq_cpp
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src>
    $<INSTALL_INTERFACE:include>
)

target_link_libraries(libpq_cpp
  PUBLIC
    PostgreSQL::PostgreSQL
)

target_compile_features(libpq_cpp PUBLIC cxx_std_17)

if(LIBPQ_CPP_BUILD_EXAMPLES)
  add_executable(example_basic
    examples/basic_usage.cpp
  )
  target_link_libraries(example_basic PRIVATE libpq_cpp::libpq_cpp)
endif()

if(LIBPQ_CPP_BUILD_TESTS)
  include(CTest)
  enable_testing()

  add_executable(integration_smoke
    tests/integration_smoke.cpp
  )
  target_link_libraries(integration_smoke PRIVATE libpq_cpp::libpq_cpp)

  add_test(
    NAME db_integration_smoke
    COMMAND integration_smoke
  )
endif()

install(TARGETS libpq_cpp
  EXPORT libpq_cppTargets
  ARCHIVE DESTINATION lib
  LIBRARY DESTINATION lib
  RUNTIME DESTINATION bin
)

install(FILES
  src/db/pg.hpp
  DESTINATION include/db
)

install(EXPORT libpq_cppTargets
  NAMESPACE libpq_cpp::
  DESTINATION lib/cmake/libpq_cpp
)
