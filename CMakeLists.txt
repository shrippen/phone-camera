# The phone's camera for a Qt app, as the QML module PhoneCamera (README.md). It stands by itself:
# nothing in here knows the app that uses it.
cmake_minimum_required(VERSION 3.24)
project(phone_camera LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 6.10 REQUIRED COMPONENTS Core Gui Qml Multimedia)
qt_standard_project_setup(REQUIRES 6.10)

qt_add_qml_module(phone_camera
    URI PhoneCamera
    OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/PhoneCamera
    VERSION 1.0
    STATIC
    SOURCES include/live_camera.h include/camera_flow.h include/camera_app.h include/permission.h
        include/picture_size.h include/screen.h include/sensor_light.h
        src/live_camera.cpp src/camera_flow.cpp src/permission.cpp src/screen.cpp src/camera_hold.h
        src/photo_camera.h src/picture_limit.h src/picture_turn.h src/question_turn.h)
# An app sees only `include`; what lies in `src` may change without a word to it.
target_include_directories(phone_camera PUBLIC include PRIVATE src)
target_link_libraries(phone_camera PUBLIC Qt6::Core Qt6::Gui Qt6::Qml Qt6::Multimedia)

if(ANDROID)
    target_sources(phone_camera PRIVATE src/photo_camera_android.cpp src/camera_app_android.cpp
        include/camera_stream.h src/camera_stream.cpp include/android_camera.h src/android_camera.cpp
        src/camera_thread.h src/lent_picture.h src/lent_picture.cpp
        src/picture_layout.h src/picture_layout.cpp)
    target_link_libraries(phone_camera PUBLIC camera2ndk mediandk)
    return()
endif()

target_sources(phone_camera PRIVATE src/photo_camera_qt.cpp src/camera_app_qt.cpp)

# Run with every build of the library itself: a failure fails it. An app that takes it in builds none.
option(PHONE_CAMERA_TESTS "Build and run the tests" ${PROJECT_IS_TOP_LEVEL})
if(NOT PHONE_CAMERA_TESTS)
    return()
endif()
function(camera_test name)
    add_executable(${name} tests/${name}.cpp ${ARGN})
    target_include_directories(${name} PRIVATE include src)
    target_link_libraries(${name} PRIVATE Qt6::Multimedia)
    add_custom_command(TARGET ${name} POST_BUILD COMMAND ${name})
endfunction()

camera_test(camera_flow_test)                           # and how it is opened, let go and started anew
target_link_libraries(camera_flow_test PRIVATE phone_camera)
camera_test(camera_hold_test)                           # when the camera runs
camera_test(camera_thread_test)                         # orders to it hold nobody up
camera_test(lent_picture_test src/lent_picture.cpp)     # its pictures are shown without a copy
camera_test(picture_layout_test src/picture_layout.cpp) # its colours, however the phone lays them out
camera_test(picture_limit_test)                         # how many pictures are out at once
camera_test(picture_size_test)                          # which size is asked for
camera_test(picture_turn_test)                          # how far a picture is turned for the person
camera_test(question_turn_test)                         # when Android's question is over
camera_test(sensor_light_test)                          # a fixed exposure as time and gain
camera_test(live_camera_test)                           # all of it together, with a camera made up
target_link_libraries(live_camera_test PRIVATE phone_camera)
