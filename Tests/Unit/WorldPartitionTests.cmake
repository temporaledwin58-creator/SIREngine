add_executable(SIRWorldPartitionTests SIRWorldPartitionTests.cpp)
target_link_libraries(SIRWorldPartitionTests PRIVATE SIR::World)
add_test(NAME streaming.world.partition COMMAND SIRWorldPartitionTests)
sir_configure_owned_target(SIRWorldPartitionTests)

# [ES] Test unitario de colisiones AABB y esferas 3D (Modulo 4.3A).
# [EN] Unit test for 3D AABB and sphere collision queries (Milestone 4.3A).
add_executable(SIRWorldCollisionTests SIRWorldCollisionTests.cpp)
target_link_libraries(SIRWorldCollisionTests PRIVATE SIR::World)
add_test(NAME world.collision.aabb COMMAND SIRWorldCollisionTests)
sir_configure_owned_target(SIRWorldCollisionTests)
