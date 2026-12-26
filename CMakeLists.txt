cmake_minimum_required(VERSION 3.24)
project(HashTableCourse LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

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

add_library(CourseCore STATIC HashTable.cpp DemoSession.cpp Quiz.cpp Bank.cpp FileUtils.cpp Input.cpp Theory.cpp)
target_include_directories(CourseCore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(CourseCore PRIVATE bcrypt crypt32)

add_executable(HashTableCourse WIN32 main.cpp App.cpp AppQuiz.cpp
    "${generated}/CourseUI.cxx" "${generated}/CourseUI.h")
set_target_properties(HashTableCourse PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/app")
target_include_directories(HashTableCourse PRIVATE "${generated}")
target_link_libraries(HashTableCourse PRIVATE CourseCore fltk::fltk)

add_executable(CourseBankTool BankTool.cpp)
target_link_libraries(CourseBankTool PRIVATE CourseCore)
if(MSVC)
    foreach(target CourseCore HashTableCourse CourseBankTool)
        target_compile_options(${target} PRIVATE /utf-8 /W4)
    endforeach()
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
install(TARGETS HashTableCourse RUNTIME DESTINATION . COMPONENT CourseRuntime)
install(DIRECTORY data/theory DESTINATION data COMPONENT CourseRuntime)
install(FILES "${questions}" DESTINATION data COMPONENT CourseRuntime)
install(FILES docs/licenses/FLTK.txt DESTINATION licenses COMPONENT CourseRuntime)
include(CTest)
if(BUILD_TESTING)
    add_executable(CourseTests tests/CoreTests.cpp)
    target_link_libraries(CourseTests PRIVATE CourseCore)
    if(MSVC)
        target_compile_options(CourseTests PRIVATE /utf-8 /W4)
    endif()
    add_test(NAME CourseCore COMMAND CourseTests "${CMAKE_CURRENT_SOURCE_DIR}/data/questions.txt"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/baseline.bank")
endif()
set(CPACK_GENERATOR ZIP)
set(CPACK_PACKAGE_NAME HashTableCourse)
set(CPACK_INSTALL_CMAKE_PROJECTS "${CMAKE_BINARY_DIR};${PROJECT_NAME};CourseRuntime;/")
include(CPack)
