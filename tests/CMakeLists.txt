# Crée un exécutable Qt Test et l'enregistre dans CTest.
function(esaip_add_test name)
    qt_add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE esaip_common Qt6::Test ${ARGN})
    add_test(NAME ${name} COMMAND ${name})
endfunction()

esaip_add_test(tst_protocol)
esaip_add_test(tst_linebuffer)
esaip_add_test(tst_validation)
esaip_add_test(tst_password esaip_server_core)
esaip_add_test(tst_database esaip_server_core)
esaip_add_test(tst_server esaip_server_core)
esaip_add_test(tst_roommanager esaip_server_core)
esaip_add_test(tst_networkclient esaip_server_core esaip_client_core)
esaip_add_test(tst_loginwindow esaip_server_core esaip_client_core)
esaip_add_test(tst_mainwindow esaip_server_core esaip_client_core)
esaip_add_test(tst_commandparser esaip_client_core)
esaip_add_test(tst_conversationstore esaip_client_core)
esaip_add_test(tst_animations esaip_client_core)

# Tests d'interface sans affichage : les fenêtres sont créées hors écran.
set_tests_properties(tst_loginwindow tst_mainwindow tst_animations
                     PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
