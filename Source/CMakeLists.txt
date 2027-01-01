include("${CMAKE_CURRENT_LIST_DIR}/../Build/CMake/SIRBuildTreeGuard.cmake")
add_subdirectory(Core)
add_subdirectory(Resources)
add_subdirectory(Renderer)
add_subdirectory(Terrain)
add_subdirectory(Mesh)
add_subdirectory(Streaming)
add_subdirectory(World)
add_subdirectory(UI)
add_subdirectory(Editor)
add_subdirectory(Audio)
add_subdirectory(Scripting)

add_executable(SIREngine Main.cpp SIRRuntimeHost.cpp SIRGLWindow.cpp SIRViewportScriptRunner.cpp SIRViewportUI.cpp)
target_link_libraries(SIREngine PRIVATE
    SIR::Core
    SIR::Resources
    SIR::Graphics
    SIR::Audio
    SIR::Scripting
    SIR::World
    SIR::Streaming
    SIR::UI
    SIR::EditorAuthoring
    SIR::MeshCache)
if(UNIX AND NOT APPLE)
    find_package(OpenGL QUIET)
    find_package(X11 QUIET)
    if(OpenGL_FOUND AND X11_FOUND AND TARGET OpenGL::GL AND TARGET X11::X11)
        target_link_libraries(SIREngine PRIVATE OpenGL::GL X11::X11)
        target_compile_definitions(SIREngine PRIVATE SIR_RUNTIME_GL_WINDOW_AVAILABLE=1)
    endif()
endif()
target_compile_definitions(SIREngine PRIVATE SIR_VERSION="${PROJECT_VERSION}")

sir_configure_owned_target(SIREngine)
