cmake_minimum_required(VERSION 3.21)

project(EsaipConnect VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Widgets Network Sql Test)

# Active AUTOMOC / AUTOUIC et les réglages recommandés par Qt.
qt_standard_project_setup()
set(CMAKE_AUTORCC ON)

# Avertissements sur notre code : l'objectif est zéro avertissement.
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(-Wall -Wextra)
endif()

enable_testing()

add_subdirectory(common)
add_subdirectory(server)
add_subdirectory(client)
add_subdirectory(tests)
