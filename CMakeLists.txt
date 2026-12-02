cmake_minimum_required(VERSION 3.21)
project(CompactPool LANGUAGES CXX)

include(GNUInstallDirs)

add_library(compactpool STATIC)
add_library(CompactPool::compactpool ALIAS compactpool)
target_compile_features(compactpool PUBLIC cxx_std_20)
set_target_properties(compactpool PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_include_directories(compactpool PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>"
    "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>"
)

if(WIN32)
    target_sources(compactpool PRIVATE compactpool/platform/windows_memory.cpp)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_sources(compactpool PRIVATE compactpool/platform/linux_memory.cpp)
else()
    message(FATAL_ERROR "CompactPool supports Windows and Linux")
endif()

install(TARGETS compactpool EXPORT CompactPoolTargets
    ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
)
install(DIRECTORY compactpool DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
    FILES_MATCHING PATTERN "*.hpp"
)
install(EXPORT CompactPoolTargets
    FILE CompactPoolConfig.cmake
    NAMESPACE CompactPool::
    DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/CompactPool"
)
