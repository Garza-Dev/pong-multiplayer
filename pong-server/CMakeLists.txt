cmake_minimum_required(VERSION 3.15)
project(PongServer CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(PongServer main.cpp)

# If we are compiling on Windows, link the Winsock library.
if(WIN32)
    target_link_libraries(PongServer PRIVATE ws2_32)
endif()