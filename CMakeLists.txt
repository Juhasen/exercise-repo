cmake_minimum_required(VERSION 3.21)
project(fwpe VERSION 2.7.3 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Threads REQUIRED)

file(GLOB FWPE_CORE_SOURCES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/src/*.cpp)
list(REMOVE_ITEM FWPE_CORE_SOURCES ${CMAKE_SOURCE_DIR}/src/main.cpp)

add_library(fwpe_core STATIC ${FWPE_CORE_SOURCES})
target_include_directories(fwpe_core PUBLIC ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(fwpe_core PUBLIC Threads::Threads)

if(MSVC)
  target_compile_options(fwpe_core PRIVATE /W3 /D_CRT_SECURE_NO_WARNINGS)
else()
  target_compile_options(fwpe_core PRIVATE -Wall)
endif()

add_executable(fwpe src/main.cpp)
target_link_libraries(fwpe PRIVATE fwpe_core)

enable_testing()

add_executable(smoke_test tests/smoke_test.cpp)
target_link_libraries(smoke_test PRIVATE fwpe_core)
add_test(NAME smoke COMMAND smoke_test WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

add_executable(rule_id_test tests/rule_id_test.cpp)
target_link_libraries(rule_id_test PRIVATE fwpe_core)
add_test(NAME rule_id COMMAND rule_id_test WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})

add_executable(diff_test tests/diff_test.cpp)
target_link_libraries(diff_test PRIVATE fwpe_core)
add_test(NAME diff COMMAND diff_test WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
