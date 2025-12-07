# Create library
add_library(io_multiplexing INTERFACE)
target_include_directories(io_multiplexing
    INTERFACE
        ${CMAKE_CURRENT_SOURCE_DIR}
)
message(STATUS "Header-only library 'io_multiplexing' created")

add_executable(server server.cpp)
target_link_libraries(server PRIVATE io_multiplexing)
message(STATUS "Target 'server' configured")

add_executable(client client.cpp)
message(STATUS "Target 'client' configured")

set(EXEC_OUTPUT_DIR ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/io_multiplexing)

foreach(target server client)
    set_target_properties(${target} PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${EXEC_OUTPUT_DIR}
    )
endforeach()