# The Kayak Ummulator audio engine. Plain C++17, no JUCE, no plugin code.

add_library(kayak_engine STATIC
    src/Engine.cpp
    src/Scales.cpp
    src/Decimator.cpp
)

target_include_directories(kayak_engine PUBLIC include)
target_compile_features(kayak_engine PUBLIC cxx_std_17)

if(KAYAK_BUILD_TESTS)
    add_executable(kayak_engine_test tests/engine_test.cpp)
    target_link_libraries(kayak_engine_test PRIVATE kayak_engine)
    add_test(NAME engine COMMAND kayak_engine_test)
endif()
