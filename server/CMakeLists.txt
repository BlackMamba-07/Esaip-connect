# Le cœur du serveur est une bibliothèque, pour que les tests puissent l'utiliser.
add_library(esaip_server_core STATIC
    ChatServer.h ChatServer.cpp
    ClientSession.h ClientSession.cpp
    AuthService.h AuthService.cpp
    ContactService.h ContactService.cpp
    HistoryService.h HistoryService.cpp
    RoomManager.h RoomManager.cpp
    Database.h Database.cpp
    PasswordHasher.h PasswordHasher.cpp
)
target_include_directories(esaip_server_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(esaip_server_core PUBLIC esaip_common Qt6::Core Qt6::Network Qt6::Sql)

qt_add_executable(esaip-server
    main.cpp
)
target_link_libraries(esaip-server PRIVATE esaip_server_core)
esaip_windows_resources(esaip-server "ESAIP Connect - serveur")
