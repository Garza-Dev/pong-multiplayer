cmake_minimum_required(VERSION 3.15)
project(PongClient CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if (APPLE)
    # Mac Paths
    set(SDL3_DIR "/opt/homebrew/Cellar/sdl3/3.4.10/lib/cmake/SDL3")
    set(SDL3_ttf_DIR "/opt/homebrew/Cellar/sdl3_ttf/3.2.2/lib/cmake/SDL3_ttf")
    set(SDL3_mixer_DIR "/opt/homebrew/Cellar/sdl3_mixer/3.2.4/lib/cmake/SDL3_mixer")
elseif (WIN32)
    # Windows Paths (You will create these folders on your PC later!)
    set(SDL3_DIR "C:/SDL3/cmake")
    set(SDL3_ttf_DIR "C:/SDL3_ttf/cmake")
    set(SDL3_mixer_DIR "C:/SDL3_mixer/cmake")
endif()

find_package(SDL3 REQUIRED)
find_package(SDL3_ttf REQUIRED)
find_package(SDL3_mixer REQUIRED)

add_executable(PongClient main.cpp)
target_link_libraries(PongClient PRIVATE SDL3::SDL3 SDL3_ttf::SDL3_ttf SDL3_mixer::SDL3_mixer)

# Copy the fonts and sounds folder into the build dir
file(COPY ${CMAKE_CURRENT_SOURCE_DIR}/fonts DESTINATION ${CMAKE_CURRENT_BINARY_DIR})
file(COPY ${CMAKE_CURRENT_SOURCE_DIR}/sounds DESTINATION ${CMAKE_CURRENT_BINARY_DIR})

# Copy the config text file into the build dir
file(COPY ${CMAKE_CURRENT_SOURCE_DIR}/config.txt DESTINATION ${CMAKE_CURRENT_BINARY_DIR})