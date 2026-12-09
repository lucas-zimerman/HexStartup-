# Conversion tests: run the HexStartup conversion code on the images in sample/ and decode the lumps it writes.
# The MT2D UI calls are stubbed (mt2d_stubs.cpp), so the tests need no terminal or window.
#
#   cmake --build build && ctest --test-dir build --output-on-failure

function(hexstartup_add_test_executable name)
    add_executable(${name}
        ${ARGN}
        mt2d_stubs.cpp
        ${PROJECT_SOURCE_DIR}/src/Image.cpp
        ${PROJECT_SOURCE_DIR}/src/Hexen.cpp
        ${PROJECT_SOURCE_DIR}/src/PPM.cpp
        ${PROJECT_SOURCE_DIR}/src/_PNG.cpp
        ${PROJECT_SOURCE_DIR}/src/SpriteImage.cpp
        ${PROJECT_SOURCE_DIR}/src/Quantize.cpp
    )
    target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/src)
    # mt2d is linked for its include paths and backend defines; the stubs provide every MT2D symbol the code uses.
    target_link_libraries(${name} PRIVATE mt2d::mt2d ${HEXSTARTUP_PNG_LIBS})
    set_target_properties(${name} PROPERTIES
        CXX_STANDARD 11
        CXX_STANDARD_REQUIRED ON
    )
    if(MSVC)
        target_compile_definitions(${name} PRIVATE _CRT_SECURE_NO_WARNINGS)
    else()
        target_compile_options(${name} PRIVATE -Wno-write-strings)
    endif()
endfunction()

# Command line mode: the test repeats the steps of src/Source.cpp's main().
hexstartup_add_test_executable(test_conversion test_conversion.cpp)
set(TEST_OUTPUT_DIR "${CMAKE_CURRENT_BINARY_DIR}/output")
file(MAKE_DIRECTORY "${TEST_OUTPUT_DIR}")
add_test(NAME sample_conversion
    COMMAND test_conversion "${PROJECT_SOURCE_DIR}/sample" "${TEST_OUTPUT_DIR}")

# Convert_Files (both modes): writes its lumps into the current directory.
hexstartup_add_test_executable(test_convert_files test_convert_files.cpp ${PROJECT_SOURCE_DIR}/src/Convert.cpp)
set(TEST_CONVERT_DIR "${CMAKE_CURRENT_BINARY_DIR}/output_convert")
file(MAKE_DIRECTORY "${TEST_CONVERT_DIR}")
add_test(NAME convert_files
    COMMAND test_convert_files "${PROJECT_SOURCE_DIR}/sample"
    WORKING_DIRECTORY "${TEST_CONVERT_DIR}")

# Command line help: the arguments that ask for it, and its text.
hexstartup_add_test_executable(test_help test_help.cpp ${PROJECT_SOURCE_DIR}/src/Help.cpp)
add_test(NAME help COMMAND test_help)

# Editor: the view, cursor and tabs logic and the preview screen (EditorModel.cpp), without the MT2D screen.
hexstartup_add_test_executable(test_editor test_editor.cpp ${PROJECT_SOURCE_DIR}/src/EditorModel.cpp)
add_test(NAME editor COMMAND test_editor)

# Color reduction (Quantize.cpp): the palette and every dither mode, on sample/gradient.png.
hexstartup_add_test_executable(test_quantize test_quantize.cpp)
add_test(NAME quantize COMMAND test_quantize "${PROJECT_SOURCE_DIR}/sample")
