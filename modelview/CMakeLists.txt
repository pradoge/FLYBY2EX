# FLYBY2 Model Viewer: inspect the screensaver's aircraft models.
# Uses the same Blue Impulse renderer and the same model table as the
# screensaver (flyby2_s/data.c and lineup.c), so what you see here is what
# flies in the screensaver. Output: build\modelview\Release\modelview.exe

set(IMPULSE_DIR  ${CMAKE_CURRENT_SOURCE_DIR}/../impulse/src)
set(FLYBY2_S_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../flyby2_s)

# Blue Impulse with its normal-window Win32 layer. Same sources as the
# impulse_win32 library minus win32dib/idummywin.c, which defines the same
# window functions again as "not allowed" stubs and would clash.
add_library(impulse_win32_viewer STATIC
	${IMPULSE_DIR}/i2dg.c     ${IMPULSE_DIR}/i2dpict.c  ${IMPULSE_DIR}/i3dg.c
	${IMPULSE_DIR}/i3dgbbox.c ${IMPULSE_DIR}/i3dgobj.c  ${IMPULSE_DIR}/i3dtext.c
	${IMPULSE_DIR}/ibmpfile.c ${IMPULSE_DIR}/icalc.c    ${IMPULSE_DIR}/icalctab.c
	${IMPULSE_DIR}/iclick.c   ${IMPULSE_DIR}/iclock.c   ${IMPULSE_DIR}/idevice.c
	${IMPULSE_DIR}/iepsfile.c ${IMPULSE_DIR}/iepslink.c ${IMPULSE_DIR}/ifield.c
	${IMPULSE_DIR}/ilncross.c ${IMPULSE_DIR}/imodel.c   ${IMPULSE_DIR}/ipolyg.c
	${IMPULSE_DIR}/ippmfile.c ${IMPULSE_DIR}/iprimrc.c  ${IMPULSE_DIR}/irender.c
	${IMPULSE_DIR}/irendlnk.c ${IMPULSE_DIR}/irendplg.c ${IMPULSE_DIR}/irendtri.c
	${IMPULSE_DIR}/iscrn.c    ${IMPULSE_DIR}/istrrc.c   ${IMPULSE_DIR}/iterrain.c
	${IMPULSE_DIR}/itiffile.c ${IMPULSE_DIR}/itmpheap.c ${IMPULSE_DIR}/itwist.c
	${IMPULSE_DIR}/iutil.c    ${IMPULSE_DIR}/ivrmfile.c
	${IMPULSE_DIR}/win32dib/iwccolor.c
	${IMPULSE_DIR}/win32dib/iwcpolyg.c
	${IMPULSE_DIR}/win32dib/iwildcat.c
	${IMPULSE_DIR}/win32dib/iwin95di.c
	${IMPULSE_DIR}/win32dib/iwinapi.c
)
target_include_directories(impulse_win32_viewer PUBLIC ${IMPULSE_DIR})
target_link_libraries(impulse_win32_viewer gdi32 user32 kernel32)

add_executable(modelview WIN32
	modelview.c
	viewcore.c
	viewcore.h
	viewinput.c
	viewinput.h
	${FLYBY2_S_DIR}/data.c
	${FLYBY2_S_DIR}/lineup.c
	${FLYBY2_S_DIR}/glow.c
	${FLYBY2_S_DIR}/canopy.c
	${FLYBY2_S_DIR}/settings.c
	${FLYBY2_S_DIR}/settingsfmt.c
)
target_include_directories(modelview PRIVATE ${FLYBY2_S_DIR})
target_link_libraries(modelview impulse_win32_viewer comdlg32 shell32 advapi32 ole32)
