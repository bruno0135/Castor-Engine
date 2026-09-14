cmake_minimum_required(VERSION 3.10)
project(CastorEngine)

find_package(fmt CONFIG REQUIRED)

add_executable(CastorEngine main.cpp)
target_link_libraries(CastorEngine PRIVATE fmt::fmt)

add_executable(HelloWorld helloworld.cpp)
target_link_libraries(HelloWorld PRIVATE fmt::fmt)
