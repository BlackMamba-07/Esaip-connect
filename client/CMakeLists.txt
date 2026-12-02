qt_add_executable(esaip-client
    main.cpp
    resources/resources.qrc
)

# Application graphique : pas de console noire au lancement sous Windows.
set_target_properties(esaip-client PROPERTIES WIN32_EXECUTABLE ON)

target_link_libraries(esaip-client PRIVATE esaip_common Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Network)
