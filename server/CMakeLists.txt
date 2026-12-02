qt_add_executable(esaip-server
    main.cpp
)

target_link_libraries(esaip-server PRIVATE esaip_common Qt6::Core Qt6::Network Qt6::Sql)
