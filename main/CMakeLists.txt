add_executable(charoite main.cpp)

target_compile_definitions(
        charoite
        PRIVATE
        CHAROITE_DEFAULT_STATIC_DIRECTORY="${CHAROITE_FRONTEND_DIST_DIRECTORY}"
)

target_link_libraries(
        charoite
        PRIVATE
        files
        server
)
