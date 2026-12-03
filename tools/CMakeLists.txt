add_executable(ecoflowprobe
    ecoflowprobe.cpp
    ../engine/ecosign.cpp
    ../engine/ecoclient.cpp
    ../engine/ecomodel.cpp
    ../engine/ecofamily.cpp)

target_include_directories(ecoflowprobe PRIVATE ../engine)
target_link_libraries(ecoflowprobe PRIVATE Qt6::Core Qt6::Network)
install(TARGETS ecoflowprobe RUNTIME DESTINATION ${KDE_INSTALL_BINDIR})
