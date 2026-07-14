cmake_minimum_required(VERSION 3.15)

project(world_gen VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(MSVC)
    add_compile_options(/EHsc)
endif()

set(ENDSTONE_API_VERSION "0.11" CACHE STRING "Endstone API version")

include(FetchContent)
FetchContent_Declare(
        endstone
        GIT_REPOSITORY https://github.com/EndstoneMC/endstone.git
        GIT_TAG v${ENDSTONE_API_VERSION}
)
FetchContent_MakeAvailable(endstone)

FetchContent_Declare(
        nlohmann_json
        GIT_REPOSITORY https://github.com/nlohmann/json.git
        GIT_TAG v3.12.0
)
FetchContent_MakeAvailable(nlohmann_json)

FetchContent_Declare(
        FastNoise2
        GIT_REPOSITORY https://github.com/Auburn/FastNoise2.git
        GIT_TAG v0.10.0-alpha
)
set(FASTNOISE2_NOISETOOL OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(FastNoise2)

FetchContent_Declare(
        fmt
        GIT_REPOSITORY https://github.com/fmtlib/fmt.git
        GIT_TAG 11.2.0
)
FetchContent_MakeAvailable(fmt)

string(TOUPPER ${PROJECT_NAME} PROJECT_NAME_UPPER)
configure_file(include/version.h.in include/version.h)

endstone_add_plugin(${PROJECT_NAME} src/Entry.cpp src/WorldGen.cpp src/registry/Identifier.cpp src/registry/WorldGenData.cpp src/registry/DensityFunction.cpp src/registry/NoiseParameters.cpp src/network/ChunkPacketBuilder.cpp)
target_include_directories(${PROJECT_NAME} PRIVATE include ${CMAKE_CURRENT_BINARY_DIR}/include)
target_link_libraries(${PROJECT_NAME} PRIVATE nlohmann_json::nlohmann_json)
target_link_libraries(${PROJECT_NAME} PRIVATE FastNoise2)
target_link_libraries(${PROJECT_NAME} PRIVATE fmt::fmt)

set(ENDSTONE_SERVER_DIR "C:/Users/misle/Documents/endstone" CACHE PATH "Endstone server root to deploy the plugin to")

if(WIN32 AND EXISTS "${ENDSTONE_SERVER_DIR}/bedrock_server/plugins")
    add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:${PROJECT_NAME}>" "${ENDSTONE_SERVER_DIR}/bedrock_server/plugins/"
            COMMENT "Deploying $<TARGET_FILE_NAME:${PROJECT_NAME}> to ${ENDSTONE_SERVER_DIR}/bedrock_server/plugins")
endif()
