add_library(ecoflow MODULE
    ecoflowengine.cpp
    ecoflowengine.h
    ecoclient.cpp
    ecoclient.h
    ecosign.cpp
    ecosign.h
    ecomodel.cpp
    ecomodel.h
    ecofamily.cpp
    ecofamily.h)
set_target_properties(ecoflow PROPERTIES PREFIX "" OUTPUT_NAME "plasma_engine_ecoflow")

target_link_libraries(ecoflow PRIVATE
    Qt6::Core
    Qt6::Network
    Plasma::Plasma5Support
    KF6::CoreAddons)

install(TARGETS ecoflow DESTINATION ${KDE_INSTALL_PLUGINDIR}/plasma5support/dataengine)
