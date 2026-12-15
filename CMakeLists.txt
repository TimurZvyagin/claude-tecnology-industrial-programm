cmake_minimum_required(VERSION 3.10)
project(CacheProxy LANGUAGES CXX)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_BINARY_DIR)
    message(FATAL_ERROR "Use a separate directory: cmake -S . -B build")
endif()

find_package(Threads REQUIRED)
add_executable(target_exec
    src/main.cpp
    src/Config.cpp
    src/Socket.cpp
    src/ProxyServer.cpp
    src/ClientSession.cpp
    src/Http.cpp
    src/UpstreamClient.cpp
    src/Cache.cpp
    src/UrlFilter.cpp
    src/Logger.cpp
)
set_target_properties(target_exec PROPERTIES
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED YES
    CXX_EXTENSIONS NO
    RUNTIME_OUTPUT_DIRECTORY "$<1:${CMAKE_BINARY_DIR}>"
)
target_include_directories(target_exec PRIVATE include)
target_link_libraries(target_exec PRIVATE Threads::Threads)
if(WIN32)
    target_link_libraries(target_exec PRIVATE ws2_32)
endif()
if(MSVC)
    target_compile_options(target_exec PRIVATE /utf-8 /W4)
endif()

configure_file(proxy.conf proxy.conf COPYONLY)
configure_file(rules.txt rules.txt COPYONLY)
