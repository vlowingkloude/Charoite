add_library(imagegen)

target_sources(
        imagegen
        PUBLIC
        FILE_SET CXX_MODULES
        FILES
        ${CMAKE_CURRENT_SOURCE_DIR}/imagegen.cppm
)

target_link_libraries(
        imagegen
        PUBLIC
        json
        http
)
