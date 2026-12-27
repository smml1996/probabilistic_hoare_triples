cmake_minimum_required(VERSION 3.18)
project(probabilistc_hoare_triples)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)

add_compile_options(-stdlib=libc++)
add_link_options(-stdlib=libc++)

include_directories(
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/src/experiments
    /opt/homebrew/opt/or-tools
)


find_package(SCIP REQUIRED)
if(TARGET libscip AND NOT TARGET SCIP::libscip)
    add_library(SCIP::libscip ALIAS libscip)
endif()

# Add Boost headers (header-only for multiprecision)
find_package(Boost REQUIRED)

# Tell CMake where to find OR-Tools
find_package(ortools CONFIG REQUIRED)

# json files
find_package(nlohmann_json REQUIRED)


# Source files (your code + generated code)
set(SOURCES
    main.cpp
        src/algorithm.cpp
        src/Belief.cpp
        src/channels.cpp
        src/experiments.cpp
        src/floats.cpp
        src/hardware_specification.cpp
        src/instruction.cpp
        src/quantum_gates.cpp
        src/solvers.cpp
        src/states.cpp
        src/utils.cpp
        src/pomdp.cpp
        src/experiments/bitflip.cpp
        src/experiments/ghz.cpp
        src/experiments/reset.cpp
        src/experiments/bellstate_reach.cpp
        src/experiments/phase_reach.cpp
        src/experiments/discrimination.cpp
)


add_executable(main ${SOURCES})
target_include_directories(main PRIVATE ${Boost_INCLUDE_DIRS})
target_link_directories(main PRIVATE /opt/homebrew/lib)
target_link_libraries(main PRIVATE
        ortools::ortools
        nlohmann_json::nlohmann_json
        c++      # libc++
)


set(SOURCES
        temp_verify.cpp
        src/algorithm.cpp
        src/Belief.cpp
        src/channels.cpp
        src/experiments.cpp
        src/floats.cpp
        src/hardware_specification.cpp
        src/instruction.cpp
        src/quantum_gates.cpp
        src/solvers.cpp
        src/states.cpp
        src/utils.cpp
        src/pomdp.cpp
        src/experiments/bitflip.cpp
        src/experiments/ghz.cpp
        src/experiments/reset.cpp
        src/experiments/bellstate_reach.cpp
        src/experiments/phase_reach.cpp
)


add_executable(temp_parse ${SOURCES})
target_include_directories(temp_parse PRIVATE ${Boost_INCLUDE_DIRS})
target_link_directories(temp_parse PRIVATE /opt/homebrew/lib)
target_link_libraries(temp_parse PRIVATE
        ortools::ortools
        nlohmann_json::nlohmann_json
        c++      # libc++
)

