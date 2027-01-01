include("${CMAKE_CURRENT_LIST_DIR}/../../Build/CMake/SIRBuildTreeGuard.cmake")
# Native SIREngine editor authoring services; source scene import is a codec.
add_library(SIREditorAuthoring STATIC
    Scene/SIREditorSceneDocument.cpp
    Scene/SIREditorTextScene.cpp
    Scene/SIREditorTextProperties.cpp
    Scene/SIREditorTextWriter.cpp
    Scene/SIREditorScalarCodec.cpp
    Scene/SIREditorScalarBinding.cpp
    Scene/SIREditorResourceReferences.cpp
    Scene/SIREditorFileSave.cpp
    Scene/SIREditorPlaySnapshot.cpp
    Scene/SIREditorTransformHistory.cpp
    Widgets/SIREditorVirtualList.cpp
    Widgets/SIREditorHierarchyModel.cpp
    Host/SIREditorSceneWorkspace.cpp)
add_library(SIR::EditorAuthoring ALIAS SIREditorAuthoring)
target_compile_features(SIREditorAuthoring PUBLIC cxx_std_17)
target_include_directories(SIREditorAuthoring PUBLIC "${PROJECT_SOURCE_DIR}/Source" "${PROJECT_SOURCE_DIR}/Build/CMake")
target_link_libraries(SIREditorAuthoring PUBLIC SIR::Core)
sir_configure_owned_target(SIREditorAuthoring)

# Native SIREditor process with integrated 3D OpenGL scene viewport and F6 Play/Stop script preview.
add_executable(SIREditor Main.cpp ../SIRGLWindow.cpp ../SIRRuntimeHost.cpp ../SIRViewportScriptRunner.cpp ../SIRViewportUI.cpp)
target_link_libraries(SIREditor PRIVATE SIR::EditorAuthoring SIR::MeshCache SIR::Scripting SIR::UI SIR::Audio SIR::Graphics SIR::Resources SIR::World)
if(UNIX AND NOT APPLE)
    find_package(OpenGL QUIET)
    find_package(X11 QUIET)
    if(OpenGL_FOUND AND X11_FOUND AND TARGET OpenGL::GL AND TARGET X11::X11)
        target_link_libraries(SIREditor PRIVATE OpenGL::GL X11::X11)
        target_compile_definitions(SIREditor PRIVATE SIR_RUNTIME_GL_WINDOW_AVAILABLE=1)
    endif()
endif()
target_compile_definitions(SIREditor PRIVATE SIR_VERSION="${PROJECT_VERSION}")
sir_configure_owned_target(SIREditor)

