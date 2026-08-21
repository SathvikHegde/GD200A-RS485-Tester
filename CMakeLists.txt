cmake_minimum_required(VERSION 3.20)
project(GD200A_RS485_Tester CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Include directories
include_directories(
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/src/serial
    ${CMAKE_CURRENT_SOURCE_DIR}/src/modbus
    ${CMAKE_CURRENT_SOURCE_DIR}/src/ui
)

include(FetchContent)

# Dear ImGui
FetchContent_Declare(
    imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG        v1.90.4
)

# ImPlot
FetchContent_Declare(
    implot
    GIT_REPOSITORY https://github.com/epezent/implot.git
    GIT_TAG        v0.16
)

FetchContent_MakeAvailable(imgui implot)

# Sources for ImGui and Backends
set(IMGUI_SRCS
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_demo.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_win32.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_dx11.cpp
)

set(IMPLOT_SRCS
    ${implot_SOURCE_DIR}/implot.cpp
    ${implot_SOURCE_DIR}/implot_items.cpp
)

include_directories(
    ${imgui_SOURCE_DIR}
    ${imgui_SOURCE_DIR}/backends
    ${implot_SOURCE_DIR}
)

# Application source files
set(APP_SRCS
    src/main.cpp
    src/serial/SerialPort.cpp
    src/modbus/ModbusRTU.cpp
    src/modbus/VFDController.cpp
    src/ui/AppUI.cpp
)

add_executable(GD200A_Tester WIN32
    ${APP_SRCS}
    ${IMGUI_SRCS}
    ${IMPLOT_SRCS}
)

target_link_libraries(GD200A_Tester PRIVATE
    d3d11
    d3dcompiler
    dxgi
    dwmapi
)

if(MSVC)
    target_compile_options(GD200A_Tester PRIVATE /W4 /WX- /O2 /permissive- /EHsc)
    # Enable DPI awareness manifest
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/app.manifest")
        set_target_properties(GD200A_Tester PROPERTIES
            LINK_FLAGS "/MANIFEST:EMBED /MANIFESTINPUT:\"${CMAKE_CURRENT_SOURCE_DIR}/app.manifest\""
        )
    endif()
endif()
