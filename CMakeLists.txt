cmake_minimum_required(VERSION 3.20)
project(ai_notes_chat LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(ai_notes_chat src/main.cpp)

if(MSVC)
  target_compile_options(ai_notes_chat PRIVATE /utf-8)
endif()
