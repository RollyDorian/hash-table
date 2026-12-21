cmake_minimum_required(VERSION 3.24)
project(HashTableCourse LANGUAGES CXX)

include(FetchContent)
find_package(FLTK 1.4 CONFIG QUIET)
if(NOT FLTK_FOUND)
    set(FLTK_BUILD_TEST OFF CACHE BOOL "")
    set(FLTK_BUILD_EXAMPLES OFF CACHE BOOL "")
    set(FLTK_BUILD_GL OFF CACHE BOOL "")
    FetchContent_Declare(fltk
        URL https://github.com/fltk/fltk/releases/download/release-1.4.5/fltk-1.4.5-source.tar.gz
        URL_HASH SHA256=eede1fb2b8e9c2e581e77082e15252145855c79aad30070ee3b24aabe2f926f1
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
    FetchContent_MakeAvailable(fltk)
endif()

set(layout "${CMAKE_CURRENT_SOURCE_DIR}/CourseUI.fl")
set(generated "${CMAKE_CURRENT_BINARY_DIR}")
add_custom_command(
    OUTPUT "${generated}/CourseUI.cxx" "${generated}/CourseUI.h"
    COMMAND fltk::fluid-cmd -c -o "${generated}/CourseUI.cxx" -h "${generated}/CourseUI.h" "${layout}"
    DEPENDS "${layout}" fltk::fluid-cmd
    VERBATIM)

add_executable(HashTableCourse WIN32 App.cpp DemoSession.cpp HashTable.cpp Quiz.cpp Bank.cpp
    "${generated}/CourseUI.cxx" "${generated}/CourseUI.h")
set_target_properties(HashTableCourse PROPERTIES
    CXX_STANDARD 14 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/app")
target_include_directories(HashTableCourse PRIVATE "${generated}")
target_link_libraries(HashTableCourse PRIVATE fltk::fltk bcrypt crypt32)
if(MSVC)
    target_compile_options(HashTableCourse PRIVATE /utf-8 /W4)
endif()
add_executable(CourseBankTool BankTool.cpp Bank.cpp Quiz.cpp)
set_target_properties(CourseBankTool PROPERTIES CXX_STANDARD 14 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)
target_link_libraries(CourseBankTool PRIVATE bcrypt crypt32)
if(MSVC)
    target_compile_options(CourseBankTool PRIVATE /utf-8 /W4)
endif()

set(questions "${CMAKE_CURRENT_BINARY_DIR}/questions.bank")
add_custom_command(OUTPUT "${questions}"
    COMMAND CourseBankTool "${CMAKE_CURRENT_SOURCE_DIR}/data/questions.txt" "${questions}"
    DEPENDS CourseBankTool "${CMAKE_CURRENT_SOURCE_DIR}/data/questions.txt" VERBATIM)
add_custom_target(CourseBank ALL DEPENDS "${questions}")
add_custom_target(CourseAssets
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/data/theory" "$<TARGET_FILE_DIR:HashTableCourse>/data/theory"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${questions}" "$<TARGET_FILE_DIR:HashTableCourse>/data/questions.bank"
    DEPENDS CourseBank VERBATIM)
add_dependencies(HashTableCourse CourseAssets)
install(TARGETS HashTableCourse RUNTIME DESTINATION .)
install(DIRECTORY data/theory DESTINATION data)
install(FILES "${questions}" DESTINATION data)
include(CTest)
if(BUILD_TESTING)
    add_executable(CourseTests tests/CoreTests.cpp DemoSession.cpp HashTable.cpp Quiz.cpp Bank.cpp)
    set_target_properties(CourseTests PROPERTIES CXX_STANDARD 14 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)
    target_include_directories(CourseTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    target_link_libraries(CourseTests PRIVATE bcrypt crypt32)
    if(MSVC)
        target_compile_options(CourseTests PRIVATE /utf-8 /W4)
    endif()
    add_test(NAME CourseCore COMMAND CourseTests "${CMAKE_CURRENT_SOURCE_DIR}/data/questions.txt")
endif()
set(CPACK_GENERATOR ZIP)
set(CPACK_PACKAGE_NAME HashTableCourse)
include(CPack)
