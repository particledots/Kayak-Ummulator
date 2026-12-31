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
    # The 0.1.0 engine, frozen: with the later controls at their defaults nothing may sound different from it.
    add_library(kayak_ref010 STATIC
        tests/ref-0.1.0/src/Engine.cpp
        tests/ref-0.1.0/src/Scales.cpp
        tests/ref-0.1.0/src/Decimator.cpp
    )
    target_include_directories(kayak_ref010 PUBLIC tests/ref-0.1.0/include)
    target_compile_features(kayak_ref010 PUBLIC cxx_std_17)
    target_link_libraries(kayak_engine_test PRIVATE kayak_engine kayak_ref010)
    add_test(NAME engine COMMAND kayak_engine_test)
endif()
