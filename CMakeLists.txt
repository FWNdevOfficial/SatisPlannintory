cmake_minimum_required(VERSION 3.19)
project(SatisPlannintory LANGUAGES CXX)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets LinguistTools)

qt_standard_project_setup()

qt_add_executable(SatisPlannintory
    WIN32 MACOSX_BUNDLE
    src/main.cpp

    src/ui/mainwindow.cpp
    src/ui/mainwindow.h
    src/ui/mainwindow.ui
    src/ui/catalogtree.h

    src/view/planview.cpp
    src/view/planview.h

    src/simulation/simulationclock.cpp
    src/simulation/simulationclock.h
    src/simulation/simulationtypes.h
    src/simulation/simulationnode.cpp
    src/simulation/simulationnode.h
    src/simulation/simulationmachine.cpp
    src/simulation/simulationmachine.h
    src/simulation/simulationworld.cpp
    src/simulation/simulationworld.h
    src/simulation/simulationadapter.cpp
    src/simulation/simulationadapter.h

    src/items/buildingitem.h
    src/items/beltitem.h
    src/items/buildings/buildingtype.h
    src/items/buildings/buildingcatalog.h
    src/items/buildings/buildingcatalog.cpp

    src/items/recipes/recipetype.h
    src/items/recipes/recipecatalog.h
    src/items/recipes/recipecatalog.cpp

    src/items/ressources/itemtype.h
    src/items/ressources/itemcatalog.h
    src/items/ressources/itemcatalog.cpp
    src/items/recipes/data/recipe_copper_ingot_base.json
    src/items/recipes/data/recipe_iron_rod_base.json
    src/items/recipes/data/recipe_screws_base.json
    src/items/recipes/data/recipe_molded_screws.json
    src/items/recipes/data/recipe_reinforced_iron_plate_base.json
    src/items/recipes/data/recipe_reinforced_iron_plate_bolted.json
    src/items/buildings/data/nodes/fluid_node.json
)

# Allows #include "planview.h" without relative paths
target_include_directories(SatisPlannintory
    PRIVATE
        src/ui
        src/view
        src/simulation
        src/items
        src/items/buildings
        src/items/recipes
        src/items/ressources
)

qt_add_translations(
    TARGETS SatisPlannintory
    TS_FILES translations/SatisPlannintory_en_US.ts
)

target_link_libraries(SatisPlannintory
    PRIVATE
        Qt::Core
        Qt::Widgets
)

install(TARGETS SatisPlannintory
    BUNDLE DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

qt_generate_deploy_app_script(
    TARGET SatisPlannintory
    OUTPUT_SCRIPT deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
)
install(SCRIPT ${deploy_script})

qt_add_resources(SatisPlannintory "building_data"
    PREFIX "/buildings"
    BASE src/items/buildings/data
    FILES
        src/items/buildings/data/production/smelter.json
        src/items/buildings/data/production/constructor.json
        src/items/buildings/data/production/assembler.json
        src/items/buildings/data/logistics/splitter.json
        src/items/buildings/data/logistics/merger.json
        src/items/buildings/data/nodes/ore_node.json
        src/items/buildings/data/nodes/fluid_node.json
)

# Embed every recipe JSON file. CONFIGURE_DEPENDS makes CMake reconfigure
# when recipe files are added or removed.
file(GLOB_RECURSE RECIPE_DATA_FILES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/items/recipes/data/*.json"
)
qt_add_resources(SatisPlannintory "recipe_data"
    PREFIX "/recipes"
    BASE src/items/recipes/data
    FILES ${RECIPE_DATA_FILES}
)

# Embed every item JSON file, same principle as the recipes
file(GLOB_RECURSE ITEM_DATA_FILES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/items/ressources/data/*.json"
)
qt_add_resources(SatisPlannintory "item_data"
    PREFIX "/items"
    BASE src/items/ressources/data
    FILES ${ITEM_DATA_FILES}
)

# Toolbar icons, available at runtime under ":/icons/"
qt_add_resources(SatisPlannintory "ui_icons"
    PREFIX "/icons"
    BASE src/ui/texture
    FILES
        src/ui/texture/tools/catalog_icon.png
        src/ui/texture/tools/verify_icon.png
        src/ui/texture/tools/draw_belt_icon.png
        src/ui/texture/tools/draw_pipe_icon.png
        src/ui/texture/tools/simulate_icon.png
)

# Building textures, available at runtime under ":/textures/buildings/"
qt_add_resources(SatisPlannintory "building_textures"
    PREFIX "/textures/buildings"
    BASE src/items/buildings/texture
    FILES
        src/items/buildings/texture/smelter.png
        src/items/buildings/texture/constructor.png
        src/items/buildings/texture/assembler.png
        src/items/buildings/texture/splitter.png
        src/items/buildings/texture/merger.png
        src/items/buildings/texture/node_ore.png
        src/items/buildings/texture/node_fluid.png
)
