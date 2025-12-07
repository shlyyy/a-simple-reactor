cmake_minimum_required(VERSION 3.14)
project(MasterSlaveReactor)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Try to find spdlog in system first, if not found, download from GitHub
find_package(spdlog QUIET)
if(NOT spdlog_FOUND)
    message(STATUS "spdlog not found in system, downloading from GitHub...")
    include(FetchContent)
    
    FetchContent_Declare(
        spdlog
        GIT_REPOSITORY https://github.com/gabime/spdlog.git
        GIT_TAG        v1.13.0  # Use a stable version
    )
    
    # Disable tests and examples to speed up build
    set(SPDLOG_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(SPDLOG_BUILD_EXAMPLE OFF CACHE BOOL "" FORCE)
    
    FetchContent_MakeAvailable(spdlog)
    message(STATUS "spdlog downloaded and configured from GitHub")
else()
    message(STATUS "Using system spdlog")
endif()

# Find required packages
find_package(Threads REQUIRED)

# Include directories
include_directories(${CMAKE_CURRENT_SOURCE_DIR})

# Source files
set(SOURCES
    logger.cc
    network_utils.cc
    thread_pool.cc
    connection.cc
    acceptor.cc
    message_handler.cc
    event_loop.cc
    master_reactor.cc
    reactor_manager.cc
)

# Header files
set(HEADERS
    logger.h
    network_utils.h
    thread_pool.h
    connection.h
    acceptor.h
    message_handler.h
    event_loop.h
    master_reactor.h
    reactor_manager.h
)

# Create library
add_library(master_slave_reactor ${SOURCES} ${HEADERS})
target_link_libraries(master_slave_reactor 
    PRIVATE 
    spdlog::spdlog
    Threads::Threads
)

# Example server executable
add_executable(example_server example_server.cc)
target_link_libraries(example_server 
    PRIVATE 
    master_slave_reactor
    spdlog::spdlog
    Threads::Threads
)

# Example client executable
add_executable(example_client example_client.cc)
target_compile_options(example_client PRIVATE -Wall -Wextra)

set(EXEC_OUTPUT_DIR ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/master_slave_reactor)

foreach(target example_server example_client)
    set_target_properties(${target} PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${EXEC_OUTPUT_DIR}
    )
endforeach()