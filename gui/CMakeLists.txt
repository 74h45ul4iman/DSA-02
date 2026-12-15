# gui/CMakeLists.txt - the MFC front end (Windows only): TheGodExperiment.exe.
# Static MFC (CMAKE_MFC_FLAG 1) + static CRT (set for every target in the root CMakeLists.txt,
# otherwise LNK2038). Unicode. GDI+ draws the Lens. data/ is copied next to the exe after each build;
# the exe finds it through GetModuleFileName, so it runs from anywhere (and from the release zip).
set(CMAKE_MFC_FLAG 1)

file(GLOB GUI_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp ${CMAKE_CURRENT_SOURCE_DIR}/lens/*.cpp ${CMAKE_CURRENT_SOURCE_DIR}/*.rc)
add_executable(TheGodExperiment WIN32 ${GUI_SOURCES})
target_link_libraries(TheGodExperiment PRIVATE tge_core gdiplus dwmapi)
target_include_directories(TheGodExperiment PRIVATE ${CMAKE_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(TheGodExperiment PRIVATE UNICODE _UNICODE WINVER=0x0A00 _WIN32_WINNT=0x0A00)
set_target_properties(TheGodExperiment PROPERTIES LINK_FLAGS "/ENTRY:wWinMainCRTStartup")

add_custom_command(TARGET TheGodExperiment POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/data $<TARGET_FILE_DIR:TheGodExperiment>/data
  COMMENT "Copying data/ next to TheGodExperiment.exe")
