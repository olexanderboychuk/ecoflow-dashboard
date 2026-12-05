cmake_minimum_required(VERSION 3.16)

project(ecoflow-dashboard VERSION 1.2.0 DESCRIPTION "EcoFlow Dashboard plasmoid" LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Network)
find_package(ECM REQUIRED NO_MODULE)
set(CMAKE_MODULE_PATH ${ECM_MODULE_PATH})
include(KDEInstallDirs)

find_package(KF6CoreAddons REQUIRED)
find_package(Plasma5Support REQUIRED)

set(PLASMOID_ID "io.github.olexanderboychuk.ecoflowdashboard")

add_subdirectory(engine)
add_subdirectory(tools)
enable_testing()
add_subdirectory(tests)

# The plasmoid package is installed under its package id, which is what
# kpackagetool6 / plasmashell look for.
install(DIRECTORY plasmoid/ DESTINATION ${KDE_INSTALL_DATADIR}/plasma/plasmoids/${PLASMOID_ID})
