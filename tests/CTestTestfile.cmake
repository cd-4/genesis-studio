# CMake generated Testfile for 
# Source directory: /home/chud/repos/director/tests
# Build directory: /home/chud/repos/director/tests
# 
# This file includes the relevant testing commands required for 
# testing this directory and lists subdirectories to be tested as well.
add_test("tst_templateengine" "/home/chud/repos/director/tests/tst_templateengine")
set_tests_properties("tst_templateengine" PROPERTIES  ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software" TIMEOUT "300" _CMAKE_TEST_BUILD_DEPENDS "/home/chud/repos/director/tests/tst_templateengine" _BACKTRACE_TRIPLES "/home/chud/repos/director/tests/CMakeLists.txt;6;add_test;/home/chud/repos/director/tests/CMakeLists.txt;12;director_test;/home/chud/repos/director/tests/CMakeLists.txt;0;")
add_test("tst_mentionresolver" "/home/chud/repos/director/tests/tst_mentionresolver")
set_tests_properties("tst_mentionresolver" PROPERTIES  ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software" TIMEOUT "300" _CMAKE_TEST_BUILD_DEPENDS "/home/chud/repos/director/tests/tst_mentionresolver" _BACKTRACE_TRIPLES "/home/chud/repos/director/tests/CMakeLists.txt;6;add_test;/home/chud/repos/director/tests/CMakeLists.txt;13;director_test;/home/chud/repos/director/tests/CMakeLists.txt;0;")
add_test("tst_project" "/home/chud/repos/director/tests/tst_project")
set_tests_properties("tst_project" PROPERTIES  ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software" TIMEOUT "300" _CMAKE_TEST_BUILD_DEPENDS "/home/chud/repos/director/tests/tst_project" _BACKTRACE_TRIPLES "/home/chud/repos/director/tests/CMakeLists.txt;6;add_test;/home/chud/repos/director/tests/CMakeLists.txt;14;director_test;/home/chud/repos/director/tests/CMakeLists.txt;0;")
add_test("tst_promptcomposer" "/home/chud/repos/director/tests/tst_promptcomposer")
set_tests_properties("tst_promptcomposer" PROPERTIES  ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software" TIMEOUT "300" _CMAKE_TEST_BUILD_DEPENDS "/home/chud/repos/director/tests/tst_promptcomposer" _BACKTRACE_TRIPLES "/home/chud/repos/director/tests/CMakeLists.txt;6;add_test;/home/chud/repos/director/tests/CMakeLists.txt;15;director_test;/home/chud/repos/director/tests/CMakeLists.txt;0;")
add_test("tst_graybox" "/home/chud/repos/director/tests/tst_graybox")
set_tests_properties("tst_graybox" PROPERTIES  ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software" TIMEOUT "300" _CMAKE_TEST_BUILD_DEPENDS "/home/chud/repos/director/tests/tst_graybox" _BACKTRACE_TRIPLES "/home/chud/repos/director/tests/CMakeLists.txt;6;add_test;/home/chud/repos/director/tests/CMakeLists.txt;16;director_test;/home/chud/repos/director/tests/CMakeLists.txt;0;")
add_test("tst_media" "/home/chud/repos/director/tests/tst_media")
set_tests_properties("tst_media" PROPERTIES  ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software" TIMEOUT "300" _CMAKE_TEST_BUILD_DEPENDS "/home/chud/repos/director/tests/tst_media" _BACKTRACE_TRIPLES "/home/chud/repos/director/tests/CMakeLists.txt;6;add_test;/home/chud/repos/director/tests/CMakeLists.txt;17;director_test;/home/chud/repos/director/tests/CMakeLists.txt;0;")
add_test("tst_chatstream" "/home/chud/repos/director/tests/tst_chatstream")
set_tests_properties("tst_chatstream" PROPERTIES  ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software" TIMEOUT "300" _CMAKE_TEST_BUILD_DEPENDS "/home/chud/repos/director/tests/tst_chatstream" _BACKTRACE_TRIPLES "/home/chud/repos/director/tests/CMakeLists.txt;6;add_test;/home/chud/repos/director/tests/CMakeLists.txt;18;director_test;/home/chud/repos/director/tests/CMakeLists.txt;0;")
add_test("tst_workflow" "/home/chud/repos/director/tests/tst_workflow")
set_tests_properties("tst_workflow" PROPERTIES  ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software" TIMEOUT "300" _CMAKE_TEST_BUILD_DEPENDS "/home/chud/repos/director/tests/tst_workflow" _BACKTRACE_TRIPLES "/home/chud/repos/director/tests/CMakeLists.txt;6;add_test;/home/chud/repos/director/tests/CMakeLists.txt;19;director_test;/home/chud/repos/director/tests/CMakeLists.txt;0;")
add_test("ui_smoke" "/home/chud/repos/director/Director" "--smoke-test")
set_tests_properties("ui_smoke" PROPERTIES  ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software" TIMEOUT "120" _CMAKE_TEST_BUILD_DEPENDS "/home/chud/repos/director/Director" _BACKTRACE_TRIPLES "/home/chud/repos/director/tests/CMakeLists.txt;22;add_test;/home/chud/repos/director/tests/CMakeLists.txt;0;")
