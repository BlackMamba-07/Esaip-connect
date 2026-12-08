# Bibliothèque statique partagée par le client, le serveur et les tests.
add_library(esaip_common STATIC
    Protocol.h Protocol.cpp
    LineBuffer.h LineBuffer.cpp
    Validation.h Validation.cpp
)

target_include_directories(esaip_common PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(esaip_common PUBLIC Qt6::Core)
