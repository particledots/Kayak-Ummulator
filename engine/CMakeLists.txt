# The Kayak Ummulator audio engine. Plain C++17, no JUCE, no plugin code.

add_library(kayak_engine STATIC
    src/Engine.cpp
    src/Scales.cpp
    src/Decimator.cpp
)

target_include_directories(kayak_engine PUBLIC include)
target_compile_features(kayak_engine PUBLIC cxx_std_17)
# Square roots and the like need not report errors (Apple's compiler never does this). Changes no result.
if(NOT MSVC)
    target_compile_options(kayak_engine PRIVATE -fno-math-errno)
endif()

if(KAYAK_BUILD_TESTS)
    add_executable(kayak_engine_test tests/engine_test.cpp)
    # The engines of earlier versions, frozen: where nothing new is used, nothing may sound different from them.
    foreach(old 0.1.0 0.2.0)
        string(REPLACE "." "" n ${old})
        add_library(kayak_ref${n} STATIC
            tests/ref-${old}/src/Engine.cpp
            tests/ref-${old}/src/Scales.cpp
            tests/ref-${old}/src/Decimator.cpp
        )
        target_include_directories(kayak_ref${n} PUBLIC tests/ref-${old}/include)
        target_compile_features(kayak_ref${n} PUBLIC cxx_std_17)
        target_link_libraries(kayak_engine_test PRIVATE kayak_ref${n})
    endforeach()
    target_link_libraries(kayak_engine_test PRIVATE kayak_engine)
    add_test(NAME engine COMMAND kayak_engine_test)
endif()
