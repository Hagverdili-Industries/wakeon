add_executable(mock_ssh
    mock_ssh.cpp
)

qt_add_executable(tst_wakeon
    tst_wakeon.cpp
)
add_dependencies(tst_wakeon mock_ssh)

target_link_libraries(tst_wakeon PRIVATE
    wakeon_core
    Qt6::Core
    Qt6::Gui
    Qt6::Network
    Qt6::Test
)

add_test(NAME tst_wakeon COMMAND tst_wakeon)
set_tests_properties(tst_wakeon PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
)

qt_add_executable(tst_qml_ui
    tst_qml_ui.cpp
)

target_link_libraries(tst_qml_ui PRIVATE
    wakeon_core
    wakeon_uiplugin
    Qt6::Core
    Qt6::Gui
    Qt6::Network
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::Svg
    Qt6::Test
)

add_test(NAME tst_qml_ui COMMAND tst_qml_ui)
set_tests_properties(tst_qml_ui PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
)
