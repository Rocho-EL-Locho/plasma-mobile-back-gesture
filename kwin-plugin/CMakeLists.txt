# KWin plugin "backgesture-edge". Must be rebuilt for every KWin version.
cmake_minimum_required(VERSION 3.20)
project(backgesture-edge)

find_package(ECM 6.0.0 REQUIRED NO_MODULE)
set(CMAKE_MODULE_PATH ${ECM_MODULE_PATH})
include(KDEInstallDirs)
include(KDECMakeSettings)
include(KDECompilerSettings NO_POLICY_SCOPE)

find_package(Qt6 CONFIG REQUIRED COMPONENTS Core DBus Widgets)
find_package(KWin REQUIRED COMPONENTS kwin)

kcoreaddons_add_plugin(backgesture-edge INSTALL_NAMESPACE "kwin/plugins")
target_sources(backgesture-edge PRIVATE main.cpp edge.cpp)
target_link_libraries(backgesture-edge PRIVATE KWin::kwin Qt6::DBus)
