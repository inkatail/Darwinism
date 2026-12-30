find_package(Qt6 REQUIRED COMPONENTS PrintSupport)
add_executable(darwinism-calculator
    src/main.cpp
    src/Decimal.cpp
    src/CalcDisplay.cpp
    src/TapeText.cpp
    src/CalcEngine.cpp
    src/ProgrammerEngine.cpp
    src/Metal.cpp
    src/KeyButton.cpp
    src/LcdWidget.cpp
    src/BasicSciPanel.cpp
    src/ProgrammerPanel.cpp
    src/LargeType.cpp
    src/PaperTape.cpp
    src/CompositorPlace.cpp
    src/ConversionData.cpp
    src/ConversionSheet.cpp
    src/CalculatorWindow.cpp)
darwinism_app(darwinism-calculator)
target_link_libraries(darwinism-calculator PRIVATE Qt6::PrintSupport)
target_compile_definitions(darwinism-calculator PRIVATE CALCULATOR_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data")
install(FILES data/darwinism-calculator.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES data/conversions.json DESTINATION ${CMAKE_INSTALL_DATADIR}/darwinism-calculator)

if(BUILD_TESTING)
    add_executable(calculator-engine-tests
        tests/CalcEngineTests.cpp
        src/Decimal.cpp
        src/CalcDisplay.cpp
        src/TapeText.cpp
        src/CalcEngine.cpp)
    target_link_libraries(calculator-engine-tests PRIVATE Qt6::Core)
    target_include_directories(calculator-engine-tests PRIVATE src)
    target_compile_definitions(calculator-engine-tests PRIVATE QT_NO_CAST_FROM_ASCII)
    add_test(NAME calculator-engine COMMAND calculator-engine-tests)

    add_executable(calculator-programmer-tests
        tests/ProgrammerEngineTests.cpp
        src/Decimal.cpp
        src/CalcDisplay.cpp
        src/ProgrammerEngine.cpp)
    target_link_libraries(calculator-programmer-tests PRIVATE Qt6::Core)
    target_include_directories(calculator-programmer-tests PRIVATE src)
    target_compile_definitions(calculator-programmer-tests PRIVATE QT_NO_CAST_FROM_ASCII)
    add_test(NAME calculator-programmer-engine COMMAND calculator-programmer-tests)

    add_executable(calculator-widget-tests
        tests/WidgetTests.cpp
        src/Decimal.cpp
        src/CalcDisplay.cpp
        src/TapeText.cpp
        src/CalcEngine.cpp
        src/ProgrammerEngine.cpp
        src/Metal.cpp
        src/KeyButton.cpp
        src/LcdWidget.cpp
        src/BasicSciPanel.cpp
        src/ProgrammerPanel.cpp
        src/LargeType.cpp
        src/PaperTape.cpp
        src/CompositorPlace.cpp
        src/ConversionData.cpp
        src/ConversionSheet.cpp
        src/CalculatorWindow.cpp)
    target_link_libraries(calculator-widget-tests PRIVATE darwinism-aqua Qt6::Widgets Qt6::PrintSupport)
    target_include_directories(calculator-widget-tests PRIVATE src)
    target_compile_definitions(calculator-widget-tests PRIVATE
        QT_NO_CAST_FROM_ASCII
        CALCULATOR_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data")
    add_test(NAME calculator-widgets COMMAND calculator-widget-tests)
    set_tests_properties(calculator-widgets PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;WAYFIRE_SOCKET=")

    add_executable(calculator-conversion-tests
        tests/ConversionTests.cpp
        src/Decimal.cpp
        src/ConversionData.cpp
        src/ConversionSheet.cpp)
    target_link_libraries(calculator-conversion-tests PRIVATE darwinism-aqua Qt6::Widgets)
    target_include_directories(calculator-conversion-tests PRIVATE src)
    target_compile_definitions(calculator-conversion-tests PRIVATE
        QT_NO_CAST_FROM_ASCII
        CALCULATOR_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data")
    add_test(NAME calculator-conversion COMMAND calculator-conversion-tests)
    set_tests_properties(calculator-conversion PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()
