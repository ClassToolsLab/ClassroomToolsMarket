find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets StateMachine Network Svg)

add_library(ClassroomToolsMarket MODULE
    classroomtoolsmarketplugin.cpp
    marketpage.cpp
    marketstore.cpp
    fastghtile.cpp
    classroomtoolsmarketplugin.h
    marketpage.h
    marketstore.h
    fastghtile.h
    ../qfastgh/qfastghinterface.h
    resources.qrc
    metadata.json
)

target_include_directories(ClassroomToolsMarket PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../qfastgh")
target_link_libraries(ClassroomToolsMarket PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::StateMachine
    Qt6::Network
    Qt6::Svg
    wecore
    wecore_embedded
)

if(WIN32)
    target_link_libraries(ClassroomToolsMarket PRIVATE user32 shell32)
endif()

set_target_properties(ClassroomToolsMarket PROPERTIES
    PREFIX ""
    RUNTIME_OUTPUT_DIRECTORY "${WE_PACKAGES_DIR}/ClassroomToolsMarket"
    LIBRARY_OUTPUT_DIRECTORY "${WE_PACKAGES_DIR}/ClassroomToolsMarket"
)
