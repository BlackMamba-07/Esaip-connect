# Le cœur du client est une bibliothèque, pour que les tests puissent l'utiliser.
add_library(esaip_client_core STATIC
    NetworkClient.h NetworkClient.cpp
    AppIcon.h AppIcon.cpp
    Animations.h Animations.cpp
    Spinner.h Spinner.cpp
    LoginWindow.h LoginWindow.cpp
    MainWindow.h MainWindow.cpp
    ContactListWidget.h ContactListWidget.cpp
    ChatView.h ChatView.cpp
    Avatar.h Avatar.cpp
    MessageBubble.h MessageBubble.cpp
    CommandParser.h CommandParser.cpp
    ConversationStore.h ConversationStore.cpp
)
target_include_directories(esaip_client_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(esaip_client_core PUBLIC esaip_common Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Network)

qt_add_executable(esaip-client
    main.cpp
    resources/resources.qrc
)

# Application graphique : pas de console noire au lancement sous Windows.
set_target_properties(esaip-client PROPERTIES WIN32_EXECUTABLE ON)

target_link_libraries(esaip-client PRIVATE esaip_client_core)
esaip_windows_resources(esaip-client "ESAIP Connect - messagerie instantanée")
