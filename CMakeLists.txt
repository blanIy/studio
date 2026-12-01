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

# ---------- Ядро (без Qt) ----------
file(GLOB CORE_SOURCES CONFIGURE_DEPENDS core/src/*.cpp)
add_library(StudioCore STATIC ${CORE_SOURCES})
target_include_directories(StudioCore PUBLIC core/include)
studio_warnings(StudioCore)

# ---------- Консольное приложение ----------
add_executable(StudioConsole console/main.cpp console/ConsoleUI.cpp)
target_include_directories(StudioConsole PRIVATE console)
target_link_libraries(StudioConsole PRIVATE StudioCore)
studio_warnings(StudioConsole)

# ---------- Проверочные программы tests/*.cpp ----------
file(GLOB TEST_SOURCES CONFIGURE_DEPENDS tests/*.cpp)
foreach(test_src IN LISTS TEST_SOURCES)
    get_filename_component(test_name ${test_src} NAME_WE)
    add_executable(${test_name} ${test_src})
    target_link_libraries(${test_name} PRIVATE StudioCore)
    studio_warnings(${test_name})
endforeach()

# ---------- Qt-приложение ----------
# ИЗМЕНИТЕ путь на свой (папка msvc2022_64 внутри Qt)
set(QT_ROOT "C:/Qt/6.12.1/msvc2022_64" CACHE PATH "Каталог Qt (msvc2022_64)")
if(EXISTS "${QT_ROOT}")
    list(APPEND CMAKE_PREFIX_PATH "${QT_ROOT}")
endif()
find_package(Qt6 QUIET COMPONENTS Widgets Multimedia Charts)

file(GLOB GUI_SOURCES CONFIGURE_DEPENDS gui/*.cpp gui/*.h)
if(Qt6_FOUND AND GUI_SOURCES)
    set(CMAKE_AUTOMOC ON)
    set(CMAKE_AUTOUIC ON)
    set(CMAKE_AUTORCC ON)
    add_executable(StudioGui ${GUI_SOURCES})
    target_include_directories(StudioGui PRIVATE gui)
    target_link_libraries(StudioGui PRIVATE StudioCore Qt6::Widgets Qt6::Multimedia Qt6::Charts)
    if(WIN32)  # копирует нужные DLL Qt рядом с exe
        find_program(WINDEPLOYQT_EXECUTABLE windeployqt HINTS "${QT_ROOT}/bin")
        if(WINDEPLOYQT_EXECUTABLE)
            add_custom_command(TARGET StudioGui POST_BUILD
                COMMAND "${WINDEPLOYQT_EXECUTABLE}" --no-translations "$<TARGET_FILE:StudioGui>")
        endif()
    endif()
else()
    message(STATUS "Qt6 не найден или gui/ пуста: цель StudioGui не создаётся")
endif()