cmake_minimum_required(VERSION 3.20)
project(Pixeler4PC LANGUAGES CXX C)

find_package(OpenSSL REQUIRED)
find_package(Threads REQUIRED)
set(EN_GIT_BUILD OFF) # GIT SFML 3.0.2
set(EN_LOCAL_BUILD ON) # Локальний SFML 3.0.2
set(EN_STATIC_SFML_LIB ON) # Локальний SFML 3.0.2. Якщо бібліотеки зібрані статично - ON. Інакше OFF.

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

if(EN_GIT_BUILD)
    include(FetchContent)
    FetchContent_Declare(SFML
        GIT_REPOSITORY https://github.com/SFML/SFML.git
        GIT_SHALLOW ON
        EXCLUDE_FROM_ALL
        SYSTEM)
    FetchContent_MakeAvailable(SFML)

elseif(EN_LOCAL_BUILD)
    if(EN_STATIC_SFML_LIB)
        set(SFML_STATIC_LIBRARIES TRUE)
    endif()
    find_package(SFML 3.0.2 REQUIRED COMPONENTS Graphics Audio)

else()
    message(FATAL_ERROR "Потрібно обрати один із варіантів збірки")
endif()

file(GLOB_RECURSE CPP_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
)

file(GLOB_RECURSE C_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.c"
)

add_executable(main ${CPP_SOURCES} ${C_SOURCES}) 

set_source_files_properties(${C_SOURCES} PROPERTIES LANGUAGE C)

set(SHIM_ROOT "${CMAKE_SOURCE_DIR}/src/pixeler/src/shim")

file(GLOB_RECURSE SHIM_ENTRIES LIST_DIRECTORIES true CONFIGURE_DEPENDS
    "${SHIM_ROOT}/*"
)

set(SHIM_INCLUDE_DIRS "${SHIM_ROOT}")
foreach(ENTRY IN LISTS SHIM_ENTRIES)
    if(IS_DIRECTORY "${ENTRY}")
        list(APPEND SHIM_INCLUDE_DIRS "${ENTRY}")
    endif()
endforeach()

target_include_directories(main PRIVATE
    "${CMAKE_SOURCE_DIR}/src"
    "${CMAKE_SOURCE_DIR}/src/pixeler"
    "${CMAKE_SOURCE_DIR}/src/pixeler/src"
    "${CMAKE_SOURCE_DIR}/src/pixeler/src/shim"
    ${SHIM_INCLUDE_DIRS}
)

target_compile_features(main PRIVATE cxx_std_20)
set_target_properties(main PROPERTIES CXX_EXTENSIONS ON)

target_compile_definitions(main PRIVATE
    JME_ENABLED=1
    ENGINE3D_DEMO_ENABLED=1
)

target_compile_options(main PRIVATE
    -Wno-unknown-pragmas
    $<$<NOT:$<CONFIG:Debug>>:-O2;-flto=auto>
)

target_link_options(main PRIVATE
    $<$<NOT:$<CONFIG:Debug>>:-O2;-flto=auto;-fuse-linker-plugin>
)


target_link_libraries(main PRIVATE SFML::Graphics SFML::Audio OpenSSL::SSL OpenSSL::Crypto Threads::Threads)
