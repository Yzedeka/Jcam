find_package(Qt6 6.8 REQUIRED COMPONENTS Test)

qt_add_executable(tst_jcam
    tst_jcam.cpp
    FakeCameraBackend.h
)

set_target_properties(tst_jcam PROPERTIES
    WIN32_EXECUTABLE FALSE
    MACOSX_BUNDLE FALSE
)

target_link_libraries(tst_jcam PRIVATE jcam_core Qt6::Test)

if(MSVC)
    target_compile_options(tst_jcam PRIVATE /W4 /permissive- /utf-8)
else()
    target_compile_options(tst_jcam PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_test(NAME jcam_tests COMMAND tst_jcam)

set_tests_properties(jcam_tests PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
)

if(WIN32)
    get_filename_component(QT_BIN_DIR "${Qt6_DIR}/../../../bin" ABSOLUTE)
    set_tests_properties(jcam_tests PROPERTIES
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:${QT_BIN_DIR}"
    )
endif()
