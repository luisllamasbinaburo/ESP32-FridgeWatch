cmake_minimum_required(VERSION 3.10)
project(fridge_sim CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(SKETCH_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../../FridgeWatch)

# Only the hardware-free parts of the sketch: the door detector and the screen
add_executable(fridge_sim main.cpp ${SKETCH_DIR}/DoorDetector.cpp ${SKETCH_DIR}/Screen.cpp)
target_include_directories(fridge_sim PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/fake ${SKETCH_DIR})

if(MSVC)
  target_compile_options(fridge_sim PRIVATE /W3 /wd4244 /wd4305 /D_CRT_SECURE_NO_WARNINGS)
else()
  target_compile_options(fridge_sim PRIVATE -Wall -Wextra)
endif()
