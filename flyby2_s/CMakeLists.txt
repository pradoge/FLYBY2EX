set(FLYBY2_S_SRCS flyby2_s.c camera.c camera.h scene.c scene.h scenelayer.c scenelayer.h data.c data.h lineup.c lineup.h glow.c glow.h glowcolors.h canopy.c canopy.h settings.c settingsfmt.c settings.h maneuver.c maneuver.h maneuver_table.h flown.c flown.h smoke.c smoke.h smoketable.c smoketable.h manlayer.c manlayer.h ${CMAKE_CURRENT_SOURCE_DIR}/../pathview/mantable.c ${CMAKE_CURRENT_SOURCE_DIR}/../pathview/mantable.h config.c flyby2_s.rc flyby2_s_res.h)

# Configure aircraft window (software renderer only): shares the model
# viewer's camera and mouse code.
set(FLYBY2_S_VIEW_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../modelview)
set(FLYBY2_S_CONFIGURATOR_SRCS configurator.c configurator.h
	${FLYBY2_S_VIEW_DIR}/viewcore.c ${FLYBY2_S_VIEW_DIR}/viewcore.h
	${FLYBY2_S_VIEW_DIR}/viewinput.c ${FLYBY2_S_VIEW_DIR}/viewinput.h)

# Edit maneuvers window (software renderer only, 12f-2): the Flight Path
# Viewer's window and Maneuver editor, the same code as pathview.exe.
set(FLYBY2_S_PATH_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../pathview)
set(FLYBY2_S_MANEDITOR_SRCS maneditor.c maneditor.h
	${FLYBY2_S_PATH_DIR}/pvwin.c ${FLYBY2_S_PATH_DIR}/pvwin.h
	${FLYBY2_S_PATH_DIR}/pathcore.c ${FLYBY2_S_PATH_DIR}/pathcore.h
	${FLYBY2_S_PATH_DIR}/editor.c ${FLYBY2_S_PATH_DIR}/editor.h)

add_executable(flyby2_s.scr WIN32 ${FLYBY2_S_SRCS} ${FLYBY2_S_CONFIGURATOR_SRCS} ${FLYBY2_S_MANEDITOR_SRCS})        # WIN32: Windows program, no console window
target_include_directories(flyby2_s.scr PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${FLYBY2_S_VIEW_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/../pathview)
target_link_libraries(flyby2_s.scr impulse_win32scsv hotas_win32 skyhawk aurora winmm comctl32 comdlg32 advapi32 shell32 ole32)

add_executable(flyby2_s_gl.scr WIN32 ${FLYBY2_S_SRCS})
target_compile_definitions(flyby2_s_gl.scr PRIVATE FLYBY_NO_CONFIGURATOR)
target_include_directories(flyby2_s_gl.scr PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/../pathview)
target_link_libraries(flyby2_s_gl.scr impulse_win32scsvogl hotas_win32 skyhawk aurora winmm comctl32 comdlg32 advapi32 shell32 ole32)
