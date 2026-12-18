cmake_minimum_required(VERSION 4.2)

project(Charoite LANGUAGES CXX)



set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPERIMENTAL_CXX_MODULE_CMAKE_API ON)
set(CHAROITE_FRONTEND_DIST_DIRECTORY "${CMAKE_BINARY_DIR}/frontend/dist")
set(CHAROITE_FRONTEND_WORK_DIRECTORY "${CMAKE_BINARY_DIR}/frontend/work")

add_subdirectory(modules/json)
add_subdirectory(modules/boost)
add_subdirectory(modules/config)
add_subdirectory(modules/images)
add_subdirectory(modules/http)
add_subdirectory(modules/llm)
add_subdirectory(modules/pricing)

add_subdirectory(modules/files)
add_subdirectory(modules/watcher)
add_subdirectory(modules/terminal)
add_subdirectory(modules/lsp)
add_subdirectory(modules/projects)
add_subdirectory(modules/models)
add_subdirectory(modules/imagegen)
add_subdirectory(modules/session)
add_subdirectory(modules/tools)
add_subdirectory(modules/uploads)
add_subdirectory(modules/compaction)
add_subdirectory(modules/agent)
add_subdirectory(modules/server)

add_subdirectory(main)

    find_program(COREPACK_EXECUTABLE corepack)
    if(COREPACK_EXECUTABLE)
        set(CHAROITE_NPM_COMMAND "${COREPACK_EXECUTABLE}" npm)
    else()
        find_program(NPM_EXECUTABLE npm REQUIRED)
        set(CHAROITE_NPM_COMMAND "${NPM_EXECUTABLE}")
    endif()

    file(GLOB_RECURSE CHAROITE_FRONTEND_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/frontend/src/*")
    file(GLOB_RECURSE CHAROITE_FRONTEND_PUBLIC CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/frontend/public/*")

    set(
            CHAROITE_FRONTEND_FILES
            "${CMAKE_CURRENT_SOURCE_DIR}/frontend/index.html"
            "${CMAKE_CURRENT_SOURCE_DIR}/frontend/package.json"
            "${CMAKE_CURRENT_SOURCE_DIR}/frontend/package-lock.json"
            "${CMAKE_CURRENT_SOURCE_DIR}/frontend/tsconfig.json"
            "${CMAKE_CURRENT_SOURCE_DIR}/frontend/vite.config.ts"
    )

    add_custom_command(
            OUTPUT "${CHAROITE_FRONTEND_WORK_DIRECTORY}/node_modules/.charoite-installed"
            COMMAND ${CMAKE_COMMAND} -E make_directory "${CHAROITE_FRONTEND_WORK_DIRECTORY}"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    ${CHAROITE_FRONTEND_FILES}
                    "${CHAROITE_FRONTEND_WORK_DIRECTORY}"
            COMMAND ${CMAKE_COMMAND} -E env "npm_config_cache=${CMAKE_BINARY_DIR}/npm-cache" ${CHAROITE_NPM_COMMAND} ci --no-audit --no-fund
            COMMAND ${CMAKE_COMMAND} -E touch "${CHAROITE_FRONTEND_WORK_DIRECTORY}/node_modules/.charoite-installed"
            WORKING_DIRECTORY "${CHAROITE_FRONTEND_WORK_DIRECTORY}"
            DEPENDS
            frontend/package.json
            frontend/package-lock.json
            COMMENT "Installing the Charoite frontend dependencies"
            VERBATIM
    )

    add_custom_command(
            OUTPUT "${CHAROITE_FRONTEND_DIST_DIRECTORY}/index.html"
            COMMAND ${CMAKE_COMMAND} -E rm -rf "${CHAROITE_FRONTEND_WORK_DIRECTORY}/src"
            COMMAND ${CMAKE_COMMAND} -E rm -rf "${CHAROITE_FRONTEND_WORK_DIRECTORY}/public"
            COMMAND ${CMAKE_COMMAND} -E copy_directory
                    "${CMAKE_CURRENT_SOURCE_DIR}/frontend/src"
                    "${CHAROITE_FRONTEND_WORK_DIRECTORY}/src"
            COMMAND ${CMAKE_COMMAND} -E copy_directory
                    "${CMAKE_CURRENT_SOURCE_DIR}/frontend/public"
                    "${CHAROITE_FRONTEND_WORK_DIRECTORY}/public"
            COMMAND ${CMAKE_COMMAND} -E env "npm_config_cache=${CMAKE_BINARY_DIR}/npm-cache" ${CHAROITE_NPM_COMMAND} run build -- --outDir "${CHAROITE_FRONTEND_DIST_DIRECTORY}" --emptyOutDir
            COMMAND ${CMAKE_COMMAND} -E copy_directory
                    "${CHAROITE_FRONTEND_WORK_DIRECTORY}/node_modules/monaco-editor/min/vs"
                    "${CHAROITE_FRONTEND_DIST_DIRECTORY}/monaco/vs"
            WORKING_DIRECTORY "${CHAROITE_FRONTEND_WORK_DIRECTORY}"
            DEPENDS
            ${CHAROITE_FRONTEND_FILES}
            ${CHAROITE_FRONTEND_SOURCES}
            ${CHAROITE_FRONTEND_PUBLIC}
            "${CHAROITE_FRONTEND_WORK_DIRECTORY}/node_modules/.charoite-installed"
            COMMENT "Building the Charoite frontend"
            VERBATIM
    )

    add_custom_target(
            charoite_frontend
            ALL
            DEPENDS "${CHAROITE_FRONTEND_DIST_DIRECTORY}/index.html"
    )

    add_dependencies(charoite charoite_frontend)

