cmake_minimum_required(VERSION 3.22)
project(jcam_portable_launcher LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(jcam_portable_launcher WIN32
    portable_launcher.cpp
    launcher.rc
)

set_target_properties(jcam_portable_launcher PROPERTIES OUTPUT_NAME "JCam-portable")
target_compile_definitions(jcam_portable_launcher PRIVATE UNICODE _UNICODE)
target_link_libraries(jcam_portable_launcher PRIVATE shell32 user32)
