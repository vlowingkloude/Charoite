add_library(config)

target_sources(
        config
        PUBLIC
        FILE_SET CXX_MODULES
        FILES
        ${CMAKE_CURRENT_SOURCE_DIR}/config.cppm
)
