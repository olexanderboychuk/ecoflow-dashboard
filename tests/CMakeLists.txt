find_package(Qt6 REQUIRED COMPONENTS Test)

qt6_add_executable(signing_test
    signing_test.cpp
    ../engine/ecosign.cpp)
target_include_directories(signing_test PRIVATE ../engine)
target_link_libraries(signing_test PRIVATE Qt6::Core Qt6::Test)
add_test(NAME signing_test COMMAND signing_test)

qt6_add_executable(model_test
    model_test.cpp
    ../engine/ecomodel.cpp
    ../engine/ecofamily.cpp)
target_include_directories(model_test PRIVATE ../engine)
target_link_libraries(model_test PRIVATE Qt6::Core Qt6::Test)
add_test(NAME model_test COMMAND model_test)

qt6_add_executable(client_test
    client_test.cpp
    ../engine/ecosign.cpp
    ../engine/ecoclient.cpp)
target_include_directories(client_test PRIVATE ../engine)
target_link_libraries(client_test PRIVATE Qt6::Core Qt6::Network Qt6::Test)
add_test(NAME client_test COMMAND client_test)

qt6_add_executable(source_test
    source_test.cpp
    ../engine/ecoflowengine.cpp
    ../engine/ecoflowengine.h
    ../engine/ecoclient.cpp
    ../engine/ecosign.cpp
    ../engine/ecomodel.cpp
    ../engine/ecofamily.cpp)
target_include_directories(source_test PRIVATE ../engine)
target_link_libraries(source_test PRIVATE Qt6::Core Qt6::Network Qt6::Test Plasma::Plasma5Support KF6::CoreAddons)
add_test(NAME source_test COMMAND source_test)

qt6_add_executable(family_test
    family_test.cpp
    ../engine/ecofamily.cpp)
target_include_directories(family_test PRIVATE ../engine)
target_link_libraries(family_test PRIVATE Qt6::Core Qt6::Test)
add_test(NAME family_test COMMAND family_test)
