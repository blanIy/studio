cmake_minimum_required(VERSION 3.21)
project(RecordingStudio LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    add_compile_options(/utf-8)
    add_compile_definitions(_CRT_SECURE_NO_WARNINGS)
endif()

function(studio_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra)
    endif()
endfunction()

file(GLOB CORE_SOURCES CONFIGURE_DEPENDS core/src/*.cpp)
add_library(StudioCore STATIC ${CORE_SOURCES})
target_include_directories(StudioCore PUBLIC core/include)
if(MSVC)
    target_compile_definitions(StudioCore PRIVATE _CRT_RAND_S)
endif()
studio_warnings(StudioCore)

add_executable(StudioConsole console/main.cpp console/ConsoleUI.cpp)
target_include_directories(StudioConsole PRIVATE console)
target_link_libraries(StudioConsole PRIVATE StudioCore)
studio_warnings(StudioConsole)

enable_testing()
file(GLOB TEST_SOURCES CONFIGURE_DEPENDS tests/*.cpp)
foreach(test_src IN LISTS TEST_SOURCES)
    get_filename_component(test_name ${test_src} NAME_WE)
    add_executable(${test_name} ${test_src})
    target_link_libraries(${test_name} PRIVATE StudioCore)
    studio_warnings(${test_name})
    # Self-tests must execute their assertions in every build configuration.
    if(MSVC)
        target_compile_options(${test_name} PRIVATE /UNDEBUG)
    else()
        target_compile_options(${test_name} PRIVATE -UNDEBUG)
    endif()
    add_test(NAME ${test_name} COMMAND ${test_name})
endforeach()

set(QT_ROOT "C:/Qt/6.12.1/msvc2022_64" CACHE PATH "Каталог Qt (msvc2022_64)")
if(EXISTS "${QT_ROOT}")
    list(APPEND CMAKE_PREFIX_PATH "${QT_ROOT}")
endif()
find_package(Qt6 QUIET COMPONENTS Widgets Svg OPTIONAL_COMPONENTS Multimedia)

file(GLOB_RECURSE GUI_SOURCES CONFIGURE_DEPENDS gui/*.cpp gui/*.h gui/*.qrc)
if(Qt6_FOUND AND GUI_SOURCES)
    set(CMAKE_AUTOMOC ON)
    set(CMAKE_AUTOUIC ON)
    set(CMAKE_AUTORCC ON)
    add_executable(StudioGui WIN32 ${GUI_SOURCES})
    target_include_directories(StudioGui PRIVATE gui gui/pages gui/widgets gui/theme)
    target_link_libraries(StudioGui PRIVATE StudioCore Qt6::Widgets Qt6::Svg)
    # Bundled demonstration audio is external to the executable and stays under the media root.
    add_custom_command(TARGET StudioGui POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E copy_directory
            "${CMAKE_CURRENT_SOURCE_DIR}/demo-media/demo_audio"
            "$<TARGET_FILE_DIR:StudioGui>/media/demo_audio"
        VERBATIM)

    if(TARGET Qt6::Multimedia)
        # Плеер треков: если модуль Multimedia не установлен, программа собирается без него
        target_link_libraries(StudioGui PRIVATE Qt6::Multimedia)
        target_compile_definitions(StudioGui PRIVATE STUDIO_HAS_MULTIMEDIA)
    endif()
    if(WIN32)
        find_program(WINDEPLOYQT_EXECUTABLE windeployqt HINTS "${QT_ROOT}/bin")
        if(WINDEPLOYQT_EXECUTABLE)
            add_custom_command(TARGET StudioGui POST_BUILD
                COMMAND "${WINDEPLOYQT_EXECUTABLE}" --no-translations "$<TARGET_FILE:StudioGui>")
        endif()
    endif()
else()
    message(STATUS "Qt6 не найден или gui/ пуста: цель StudioGui не создаётся")
endif()