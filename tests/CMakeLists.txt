find_package(Qt6 REQUIRED COMPONENTS Test)

function(director_test name)
    add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE directorcore Qt6::Test)
    add_test(NAME ${name} COMMAND ${name})
    set_tests_properties(${name} PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software"
        TIMEOUT 300)
endfunction()

director_test(tst_templateengine)
director_test(tst_mentionresolver)
director_test(tst_project)
director_test(tst_cutlist)
director_test(tst_promptcomposer)
director_test(tst_graybox)
director_test(tst_media)
director_test(tst_chatstream)
director_test(tst_mcp)
director_test(tst_workflow)

# Launches the real app offscreen, visits every section and fails on any QML warning.
add_test(NAME ui_smoke COMMAND director --smoke-test)
set_tests_properties(ui_smoke PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software"
    TIMEOUT 120)
