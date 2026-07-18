cmake_minimum_required(VERSION 3.16)

project(DTS-1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(Qt6 6.2 REQUIRED COMPONENTS
    Core
    Quick
    Multimedia
    SerialPort
    QuickControls2
)

find_package(OpenCV REQUIRED)

# ONNX Runtime
set(ONNXRUNTIME_DIR ${CMAKE_SOURCE_DIR}/third_party/onnxruntime)

add_executable(DTS-1
    main.cpp

    serialmanager.h
    serialmanager.cpp

    balldetector.h
    balldetector.cpp

    resources.qrc

    balltracker.h
    balltracker.cpp
    balldetectorworker.h balldetectorworker.cpp
    README.md


)

target_include_directories(DTS-1 PRIVATE
    ${OpenCV_INCLUDE_DIRS}
    ${ONNXRUNTIME_DIR}/include
)

target_link_directories(DTS-1 PRIVATE
    ${ONNXRUNTIME_DIR}/lib
)

target_link_libraries(DTS-1 PRIVATE
    Qt6::Core
    Qt6::Quick
    Qt6::Multimedia
    Qt6::SerialPort

    ${OpenCV_LIBS}
    Qt6::QuickControls2

    onnxruntime
)
# Automatically copy the models directory to the build output directory
# Automatically copy the models directory AND the ONNX DLL to the build output directory
# Automatically copy the models directory AND all ONNX DLLs to the build output directory
add_custom_command(TARGET DTS-1 POST_BUILD
    # 1. Copy the models folder
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/models"
        "$<TARGET_FILE_DIR:DTS-1>/models"

    # 2. Copy the Core ONNX Runtime DLL
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${ONNXRUNTIME_DIR}/lib/onnxruntime.dll"
        "$<TARGET_FILE_DIR:DTS-1>/onnxruntime.dll"

    # 3. Copy the ONNX CUDA Provider DLLs (Prevents CPU Fallback)
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${ONNXRUNTIME_DIR}/lib/onnxruntime_providers_shared.dll"
        "$<TARGET_FILE_DIR:DTS-1>/onnxruntime_providers_shared.dll"

    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${ONNXRUNTIME_DIR}/lib/onnxruntime_providers_cuda.dll"
        "$<TARGET_FILE_DIR:DTS-1>/onnxruntime_providers_cuda.dll"

    # 4. Copy cuDNN for GPU support
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${ONNXRUNTIME_DIR}/lib/cudnn64_9.dll"
            "$<TARGET_FILE_DIR:DTS-1>/cudnn64_9.dll"
)