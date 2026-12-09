cmake_minimum_required(VERSION 3.21)

project(EsaipConnect VERSION 1.0.0 LANGUAGES CXX)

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

# Numéro de version unique (project ci-dessus), visible dans le code.
add_compile_definitions(ESAIP_VERSION="${PROJECT_VERSION}")

# Sous Windows : icône et fiche de version dans chaque exécutable,
# comme une application installée (Explorateur, barre des tâches, Propriétés).
if(WIN32)
    enable_language(RC)
    # windres (MinGW) ne met pas de guillemets autour des chemins d'inclusion :
    # avec un espace dans le dossier du projet (« ESAIP CONNECT »), il échoue.
    # Notre .rc n'a besoin ni des inclusions ni des définitions du C++ : on
    # ne garde que l'essentiel de la commande.
    set(CMAKE_RC_COMPILE_OBJECT "<CMAKE_RC_COMPILER> -O coff -i <SOURCE> -o <OBJECT>")
endif()
function(esaip_windows_resources target description)
    if(NOT WIN32)
        return()
    endif()
    set(ESAIP_TARGET ${target})
    set(ESAIP_DESCRIPTION ${description})
    set(ESAIP_ICON_FILE "${PROJECT_SOURCE_DIR}/client/resources/logo/esaip-connect.ico")
    set(rc "${CMAKE_CURRENT_BINARY_DIR}/${target}.rc")
    configure_file("${PROJECT_SOURCE_DIR}/cmake/windows_app.rc.in" "${rc}" @ONLY)
    target_sources(${target} PRIVATE "${rc}")
endfunction()

enable_testing()

add_subdirectory(common)
add_subdirectory(server)
add_subdirectory(client)
add_subdirectory(tests)
