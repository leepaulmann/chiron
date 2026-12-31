# Reimplemented game functions, tested on made-up data.
set(ENGINE_SOURCES ${CMAKE_SOURCE_DIR}/src/engine/base.c ${CMAKE_SOURCE_DIR}/src/engine/tech.c ${CMAKE_SOURCE_DIR}/src/engine/map.c ${CMAKE_SOURCE_DIR}/src/engine/mapgen.c ${CMAKE_SOURCE_DIR}/src/engine/quiet.c ${CMAKE_SOURCE_DIR}/src/engine/production.c ${CMAKE_SOURCE_DIR}/src/engine/upkeep.c ${CMAKE_SOURCE_DIR}/src/engine/social.c ${CMAKE_SOURCE_DIR}/src/engine/faction.c ${CMAKE_SOURCE_DIR}/src/engine/diplomacy.c ${CMAKE_SOURCE_DIR}/src/engine/relations.c ${CMAKE_SOURCE_DIR}/src/engine/strategy.c ${CMAKE_SOURCE_DIR}/src/engine/build.c ${CMAKE_SOURCE_DIR}/src/engine/veh.c ${CMAKE_SOURCE_DIR}/src/engine/vehdraw.c ${CMAKE_SOURCE_DIR}/src/ui/worldwin.c ${CMAKE_SOURCE_DIR}/src/engine/spot.c ${CMAKE_SOURCE_DIR}/src/engine/council.c ${CMAKE_SOURCE_DIR}/src/engine/path.c ${CMAKE_SOURCE_DIR}/src/engine/score.c ${CMAKE_SOURCE_DIR}/src/engine/move.c ${CMAKE_SOURCE_DIR}/src/engine/combat.c ${CMAKE_SOURCE_DIR}/src/engine/events.c ${CMAKE_SOURCE_DIR}/src/engine/ai.c ${CMAKE_SOURCE_DIR}/src/engine/setup.c ${CMAKE_SOURCE_DIR}/src/engine/probe.c ${CMAKE_SOURCE_DIR}/src/engine/save.c ${CMAKE_SOURCE_DIR}/src/engine/rules.c ${CMAKE_SOURCE_DIR}/src/engine/palette.c ${CMAKE_SOURCE_DIR}/src/engine/buffer.c ${CMAKE_SOURCE_DIR}/src/engine/text.c ${CMAKE_SOURCE_DIR}/src/engine/sprite.c ${CMAKE_SOURCE_DIR}/src/engine/texture.c ${CMAKE_SOURCE_DIR}/src/engine/bufobj.c ${CMAKE_SOURCE_DIR}/src/engine/bufimg.c ${CMAKE_SOURCE_DIR}/src/engine/win.c ${CMAKE_SOURCE_DIR}/src/engine/screen.c ${CMAKE_SOURCE_DIR}/src/engine/button.c ${CMAKE_SOURCE_DIR}/src/engine/scroll.c ${CMAKE_SOURCE_DIR}/src/engine/menu.c ${CMAKE_SOURCE_DIR}/src/engine/dialog.c ${CMAKE_SOURCE_DIR}/src/engine/strings.c ${CMAKE_SOURCE_DIR}/src/engine/edit.c ${CMAKE_SOURCE_DIR}/src/engine/bufdraw.c ${CMAKE_SOURCE_DIR}/src/engine/font.c ${CMAKE_SOURCE_DIR}/src/engine/life.c ${CMAKE_SOURCE_DIR}/src/ui/pickwin.c ${CMAKE_SOURCE_DIR}/src/ui/artload.c ${CMAKE_SOURCE_DIR}/src/ui/alphamenu.c ${CMAKE_SOURCE_DIR}/src/ui/picktech.c ${CMAKE_SOURCE_DIR}/src/ui/selpart.c ${CMAKE_SOURCE_DIR}/src/ui/prodpicker.c ${CMAKE_SOURCE_DIR}/src/ui/infowin.c ${CMAKE_SOURCE_DIR}/src/ui/famewin.c ${CMAKE_SOURCE_DIR}/src/ui/monuwin.c ${CMAKE_SOURCE_DIR}/src/ui/tutwin.c ${CMAKE_SOURCE_DIR}/src/ui/prefwin.c ${CMAKE_SOURCE_DIR}/src/ui/statuswin.c ${CMAKE_SOURCE_DIR}/src/ui/councwin.c ${CMAKE_SOURCE_DIR}/src/ui/diplopop.c ${CMAKE_SOURCE_DIR}/src/ui/socialwin.c ${CMAKE_SOURCE_DIR}/src/ui/ratingwin.c ${CMAKE_SOURCE_DIR}/src/ui/newtechwin.c ${CMAKE_SOURCE_DIR}/src/ui/designwin.c ${CMAKE_SOURCE_DIR}/src/ui/reportwin.c ${CMAKE_SOURCE_DIR}/src/ui/reportif.c ${CMAKE_SOURCE_DIR}/src/ui/battlewin.c ${CMAKE_SOURCE_DIR}/src/ui/setupwin.c ${CMAKE_SOURCE_DIR}/src/ui/messagewin.c ${CMAKE_SOURCE_DIR}/src/ui/planwin.c ${CMAKE_SOURCE_DIR}/src/ui/datalink.c ${CMAKE_SOURCE_DIR}/src/ui/help.c ${CMAKE_SOURCE_DIR}/src/ui/basewin.c ${CMAKE_SOURCE_DIR}/src/ui/mapwin.c ${CMAKE_SOURCE_DIR}/src/ui/console.c ${CMAKE_SOURCE_DIR}/src/ui/transitions.c ${CMAKE_SOURCE_DIR}/src/engine/phrase.c ${CMAKE_SOURCE_DIR}/src/engine/monuments.c ${CMAKE_SOURCE_DIR}/src/engine/turn.c ${CMAKE_SOURCE_DIR}/src/ui/diplowin.c ${CMAKE_SOURCE_DIR}/src/ui/maininterface.c ${CMAKE_SOURCE_DIR}/src/ui/setupdlg.c ${CMAKE_SOURCE_DIR}/src/ui/netmsg.c ${CMAKE_SOURCE_DIR}/src/ui/numdlg.c ${CMAKE_SOURCE_DIR}/src/ui/multiwin.c ${CMAKE_SOURCE_DIR}/src/engine/unittext.c ${CMAKE_SOURCE_DIR}/src/engine/startup.c ${CMAKE_SOURCE_DIR}/src/ui/popups.c ${CMAKE_SOURCE_DIR}/src/ui/credits.c ${CMAKE_SOURCE_DIR}/src/ui/interlude.c ${CMAKE_SOURCE_DIR}/src/engine/sound.c ${CMAKE_SOURCE_DIR}/src/ui/filebox.c ${CMAKE_SOURCE_DIR}/src/ui/savedlg.c ${CMAKE_SOURCE_DIR}/src/ui/replay.c ${CMAKE_SOURCE_DIR}/src/ui/popup.c ${CMAKE_SOURCE_DIR}/src/engine/prefs.c ${CMAKE_SOURCE_DIR}/src/ui/scened.c ${CMAKE_SOURCE_DIR}/src/ui/frontend.c ${CMAKE_SOURCE_DIR}/src/ui/commlink.c ${CMAKE_SOURCE_DIR}/src/engine/vehanim.c ${CMAKE_SOURCE_DIR}/src/ui/turnflow.c ${CMAKE_SOURCE_DIR}/src/engine/vecmath.c ${CMAKE_SOURCE_DIR}/src/engine/model.c ${CMAKE_SOURCE_DIR}/src/engine/flic.c ${CMAKE_SOURCE_DIR}/src/ui/filewidget.c ${CMAKE_SOURCE_DIR}/src/engine/fileutil.c ${CMAKE_SOURCE_DIR}/src/engine/textfile.c ${CMAKE_SOURCE_DIR}/src/ui/basepop.c ${CMAKE_SOURCE_DIR}/src/engine/dlgwidget.c ${CMAKE_SOURCE_DIR}/src/ui/colortables.c ${CMAKE_SOURCE_DIR}/src/engine/caviar.c ${CMAKE_SOURCE_DIR}/src/engine/winplumb.c ${CMAKE_SOURCE_DIR}/src/ui/listui.c ${CMAKE_SOURCE_DIR}/src/engine/soundeng.c ${CMAKE_SOURCE_DIR}/src/engine/checksum.c ${CMAKE_SOURCE_DIR}/src/engine/eavideo.c ${CMAKE_SOURCE_DIR}/src/engine/netwrap.c ${CMAKE_SOURCE_DIR}/src/engine/menuevt.c ${CMAKE_SOURCE_DIR}/src/engine/tasks.c ${CMAKE_SOURCE_DIR}/src/engine/graphicwin.c ${CMAKE_SOURCE_DIR}/src/ui/movie.c ${CMAKE_SOURCE_DIR}/src/engine/netsynch.c ${CMAKE_SOURCE_DIR}/src/engine/jackalnet.c ${CMAKE_SOURCE_DIR}/src/engine/eacontainer.c ${CMAKE_SOURCE_DIR}/src/engine/arena.c ${CMAKE_SOURCE_DIR}/src/engine/netgame.c ${CMAKE_SOURCE_DIR}/src/ui/netsetup.c ${CMAKE_SOURCE_DIR}/src/engine/nethandler.c ${CMAKE_SOURCE_DIR}/src/engine/netconsole.c ${CMAKE_SOURCE_DIR}/src/engine/jacknet_lib.c ${CMAKE_SOURCE_DIR}/src/engine/netturn.c ${CMAKE_SOURCE_DIR}/src/engine/statinit.c ${CMAKE_SOURCE_DIR}/src/engine/eacodec.c ${CMAKE_SOURCE_DIR}/src/ui/debugwin.c ${CMAKE_SOURCE_DIR}/src/engine/zlib.c ${CMAKE_SOURCE_DIR}/src/ui/uilife.c ${CMAKE_SOURCE_DIR}/src/engine/helpers.c ${CMAKE_SOURCE_DIR}/src/engine/netlife.c ${CMAKE_SOURCE_DIR}/src/engine/uncalled.c ${CMAKE_SOURCE_DIR}/src/engine/bufshape.c ${CMAKE_SOURCE_DIR}/src/ui/ddsetup.c ${CMAKE_SOURCE_DIR}/src/engine/netopen.c ${CMAKE_SOURCE_DIR}/src/ui/uilife2.c ${CMAKE_SOURCE_DIR}/src/engine/jackdd.c ${CMAKE_SOURCE_DIR}/src/engine/jacksess.c ${CMAKE_SOURCE_DIR}/src/engine/smallfn.c ${CMAKE_SOURCE_DIR}/src/engine/jackvideo.c ${CMAKE_SOURCE_DIR}/src/ui/uirec.c ${CMAKE_SOURCE_DIR}/src/ui/winmain.c ${CMAKE_SOURCE_DIR}/src/engine/jacklobby.c ${CMAKE_SOURCE_DIR}/src/engine/logicrec.c ${CMAKE_SOURCE_DIR}/src/engine/toolrec.c
    ${CMAKE_SOURCE_DIR}/src/engine/hooks.c ${CMAKE_SOURCE_DIR}/src/engine/journal.c ${CMAKE_SOURCE_DIR}/src/engine/code.c ${CMAKE_SOURCE_DIR}/src/engine/game.c)
foreach(name sound tech map mapgen base social faction diplomacy relations strategy build veh vehdraw unittext startup spot council path score move combat events ai setup probe save rules palette buffer text sprite texture bufobj bufimg font bufdraw win button scroll menu dialog strings edit screen hooks phrase monuments turn prefs vehanim vecmath flic fileutil textfile dlgwidget caviar soundeng checksum eavideo netwrap menuevt eacontainer arena netgame jacknet_lib zlib)
  add_executable(engine_${name} engine_${name}.c ${ENGINE_SOURCES})
  add_test(NAME engine_${name} COMMAND engine_${name})
endforeach()
foreach(name pickwin filebox savedlg artload picktech selpart prodpicker infowin famewin monuwin tutwin prefwin statuswin councwin diplopop socialwin ratingwin newtechwin designwin reportwin battlewin setupwin messagewin planwin datalink help basewin mapwin console worldwin transitions diplowin maininterface setupdlg numdlg multiwin credits interlude popup scened frontend turnflow filewidget basepop colortables listui movie netsetup debugwin)
  add_executable(ui_${name} ui_${name}.c ${ENGINE_SOURCES})
  add_test(NAME ui_${name} COMMAND ui_${name})
endforeach()

# The high-resolution text layer (the host's, not the engine's).
add_executable(host_hires host_hires.c ${CMAKE_SOURCE_DIR}/src/win32/gdi32_hires.c)
target_include_directories(host_hires PRIVATE ${CMAKE_SOURCE_DIR}/src/win32)
target_link_libraries(host_hires PkgConfig::FREETYPE m pthread)
add_test(NAME host_hires COMMAND host_hires)
add_executable(host_resample host_resample.c ${CMAKE_SOURCE_DIR}/src/win32/resample.c)
set_source_files_properties(${CMAKE_SOURCE_DIR}/src/win32/resample.c PROPERTIES COMPILE_OPTIONS "-O3;-msse2;-mfpmath=sse")
target_link_libraries(host_resample m pthread)
add_test(NAME host_resample COMMAND host_resample)
add_executable(host_settings host_settings.c ${CMAKE_SOURCE_DIR}/src/install/settings.c ${CMAKE_SOURCE_DIR}/src/install/install.c)
target_include_directories(host_settings PRIVATE ${CMAKE_SOURCE_DIR}/src/install)
target_link_libraries(host_settings m)
add_test(NAME host_settings COMMAND host_settings)

# Loader tests use a small Win32 program built with mingw, so they run without
# any game files.
find_program(MINGW_CC i686-w64-mingw32-gcc)
if(NOT MINGW_CC)
  message(STATUS "i686-w64-mingw32-gcc not found; loader tests disabled")
  return()
endif()

# Each test program is a freestanding Win32 executable linked only against
# kernel32, like the game.
set(TEST_PES)
foreach(name hello seh overlay)
  set(exe ${CMAKE_CURRENT_BINARY_DIR}/${name}.exe)
  add_custom_command(
    OUTPUT ${exe}
    COMMAND ${MINGW_CC} -O1 -ffreestanding -nostdlib -fno-stack-protector -fno-builtin
            -Wl,--entry=_start@0 -Wl,--dynamicbase -Wl,--subsystem,windows
            -o ${exe} ${CMAKE_CURRENT_SOURCE_DIR}/pe/${name}.c -lkernel32
    DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/pe/${name}.c)
  list(APPEND TEST_PES ${exe})
endforeach()
set(exe ${CMAKE_CURRENT_BINARY_DIR}/threads.exe)
add_custom_command(
  OUTPUT ${exe}
  COMMAND ${MINGW_CC} -O1 -ffreestanding -nostdlib -fno-stack-protector -fno-builtin
          -Wl,--entry=_start@0 -Wl,--dynamicbase -Wl,--subsystem,windows
          -o ${exe} ${CMAKE_CURRENT_SOURCE_DIR}/pe/threads.c -lkernel32 -lwinmm
  DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/pe/threads.c)
list(APPEND TEST_PES ${exe})
add_custom_target(test_pe ALL DEPENDS ${TEST_PES})

foreach(mode preferred relocated)
  add_test(NAME loader_${mode}
           COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/run_hello.sh $<TARGET_FILE:chiron>
                   ${CMAKE_CURRENT_BINARY_DIR}/hello.exe ${mode})
endforeach()
add_test(NAME seh
         COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/run_hello.sh $<TARGET_FILE:chiron>
                 ${CMAKE_CURRENT_BINARY_DIR}/seh.exe preferred)
add_test(NAME threads
         COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/run_hello.sh $<TARGET_FILE:chiron>
                 ${CMAKE_CURRENT_BINARY_DIR}/threads.exe preferred)
add_test(NAME overlay
         COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/run_hello.sh $<TARGET_FILE:chiron>
                 ${CMAKE_CURRENT_BINARY_DIR}/overlay.exe overlay)

# Every shim must pop as many argument bytes as the Windows function it
# replaces; mingw's import libraries record the real sizes.
execute_process(COMMAND ${MINGW_CC} -print-file-name=libkernel32.a OUTPUT_VARIABLE MINGW_KERNEL32
                OUTPUT_STRIP_TRAILING_WHITESPACE)
get_filename_component(MINGW_LIB_DIR ${MINGW_KERNEL32} DIRECTORY)
add_test(NAME stdcall_sizes
         COMMAND Python3::Interpreter -I ${CMAKE_SOURCE_DIR}/tools/check_stdcall.py $<TARGET_FILE:chiron>
                 ${MINGW_LIB_DIR} ${SHIM_EXPORT_SOURCES})
