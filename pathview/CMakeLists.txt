# FLYBY2 Flight Path Viewer and maneuver editor.
# Same Blue Impulse renderer (impulse_win32_viewer, defined in
# modelview/CMakeLists.txt), the same Aurora field/smoke code and the same
# flight code and maneuver table (flyby2_s/maneuver.c, maneuver_table.h)
# as the screensaver. It also reads your maneuvers from the screensaver's
# settings file (settings.c, manlayer.c; shown read-only, 12f), and it
# shows the scenes of two or three aircraft (scene.c, scenelayer.c, with the
# screensaver's camera from camera.c; 10c-2), with the screensaver's smoke
# per aircraft (smoke.c and its table smoketable.c; Bucket 14).
# pvwin.c (the window, menus, mouse and keys), pathcore.c and editor.c are
# also built into the screensaver's Edit maneuvers window (12f-2).
# Output: build\pathview\Release\pathview.exe

set(FLYBY2_S_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../flyby2_s)

add_executable(pathview WIN32
	pathview.c
	pvwin.c
	pvwin.h
	pathcore.c
	pathcore.h
	mantable.c
	mantable.h
	editor.c
	editor.h
	${FLYBY2_S_DIR}/maneuver.c
	${FLYBY2_S_DIR}/maneuver.h
	${FLYBY2_S_DIR}/maneuver_table.h
	${FLYBY2_S_DIR}/flown.c
	${FLYBY2_S_DIR}/flown.h
	${FLYBY2_S_DIR}/scene.c
	${FLYBY2_S_DIR}/scene.h
	${FLYBY2_S_DIR}/scenelayer.c
	${FLYBY2_S_DIR}/scenelayer.h
	${FLYBY2_S_DIR}/camera.c
	${FLYBY2_S_DIR}/camera.h
	${FLYBY2_S_DIR}/smoke.c
	${FLYBY2_S_DIR}/smoke.h
	${FLYBY2_S_DIR}/smoketable.c
	${FLYBY2_S_DIR}/smoketable.h
	${FLYBY2_S_DIR}/data.c
	${FLYBY2_S_DIR}/lineup.c
	${FLYBY2_S_DIR}/settings.c
	${FLYBY2_S_DIR}/settingsfmt.c
	${FLYBY2_S_DIR}/manlayer.c
	${FLYBY2_S_DIR}/manlayer.h
)
target_include_directories(pathview PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${FLYBY2_S_DIR})

# Where Save writes the table: flyby2_s/maneuver_table.h in this source tree.
target_compile_definitions(pathview PRIVATE FLYBY2_SOURCE_DIR="${CMAKE_SOURCE_DIR}")

target_link_libraries(pathview aurora impulse_win32_viewer comdlg32 advapi32 shell32 ole32)
