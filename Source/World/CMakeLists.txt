include("${CMAKE_CURRENT_LIST_DIR}/../../Build/CMake/SIRBuildTreeGuard.cmake")
add_library(SIRWorldHLOD STATIC HLOD/SIRWorldHLOD.cpp HLOD/SIRWorldHLODGRDG.cpp HLOD/SIRWorldHLODManifest.cpp HLOD/SIRWorldHLODPins.cpp HLOD/SIRWorldHLODDemand.cpp HLOD/SIRWorldHLODProjection.cpp)
add_library(SIR::WorldHLOD ALIAS SIRWorldHLOD)
target_include_directories(SIRWorldHLOD PUBLIC "${PROJECT_SOURCE_DIR}/Source" "${PROJECT_SOURCE_DIR}/Build/CMake")
target_compile_features(SIRWorldHLOD PUBLIC cxx_std_17)
target_link_libraries(SIRWorldHLOD PUBLIC SIR::Resources)
sir_configure_owned_target(SIRWorldHLOD)

# [ES] Particion espacial y colisiones AABB/esfera 3D sin asignacion dinamica.
# [EN] Spatial demand generation and allocation-free 3D AABB/sphere collision queries.
add_library(SIRWorld STATIC Partition/SIRWorldPartition.cpp Collision/SIRWorldCollision.cpp)
add_library(SIR::World ALIAS SIRWorld)
target_include_directories(SIRWorld PUBLIC
    "${PROJECT_SOURCE_DIR}/Source"
    "${PROJECT_SOURCE_DIR}/Build/CMake")
target_compile_features(SIRWorld PUBLIC cxx_std_17)
target_link_libraries(SIRWorld PUBLIC SIR::Streaming)
sir_configure_owned_target(SIRWorld)
