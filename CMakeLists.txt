cmake_minimum_required(VERSION 3.20)
project(chiron C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_EXTENSIONS ON)
set(CMAKE_POSITION_INDEPENDENT_CODE OFF)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
  message(FATAL_ERROR "Chiron hosts 32-bit Windows code and must be built for i686 (use `nix develop`).")
endif()

add_compile_definitions(_GNU_SOURCE _FILE_OFFSET_BITS=64 _TIME_BITS=64)
# Windows code only keeps the stack 4-byte aligned, so every function we
# expose to it must realign before using SSE spills. Signed arithmetic wraps,
# as it does in the game code that reimplementations must match.
add_compile_options(-Wall -Wno-unused-parameter -mincoming-stack-boundary=2 -fno-strict-aliasing
                    -fno-omit-frame-pointer -fwrapv)
add_link_options(-no-pie)

# The window's lanczos scaling runs per frame on the CPU, so it is optimised whatever the build type.
set_source_files_properties(src/win32/resample.c src/win32/gdi32_terrain.c PROPERTIES COMPILE_OPTIONS "-O3;-msse2;-mfpmath=sse")

find_package(Python3 REQUIRED COMPONENTS Interpreter)
find_package(Threads REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(SDL2 REQUIRED IMPORTED_TARGET sdl2)
pkg_check_modules(FREETYPE REQUIRED IMPORTED_TARGET freetype2)
pkg_check_modules(FONTCONFIG REQUIRED IMPORTED_TARGET fontconfig)

# Each shim DLL's export table is generated from its WINAPI functions.
function(shim_exports symbol dll)
  set(out ${CMAKE_BINARY_DIR}/gen/${symbol}.c)
  list(TRANSFORM ARGN PREPEND ${CMAKE_SOURCE_DIR}/)
  add_custom_command(
    OUTPUT ${out}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_BINARY_DIR}/gen
    COMMAND Python3::Interpreter -I ${CMAKE_SOURCE_DIR}/tools/gen_exports.py ${symbol} ${dll} ${out} ${ARGN}
    DEPENDS ${CMAKE_SOURCE_DIR}/tools/gen_exports.py ${ARGN})
  set(SHIM_EXPORT_SOURCES ${SHIM_EXPORT_SOURCES} ${out} PARENT_SCOPE)
endfunction()

set(KERNEL32_SOURCES src/win32/kernel32_proc.c src/win32/kernel32_file.c src/win32/seh.c)
set(USER32_SOURCES src/win32/user32_window.c src/win32/user32_msg.c src/win32/user32_misc.c src/win32/user32_listbox.c)
set(GDI32_SOURCES src/win32/gdi32_obj.c src/win32/gdi32_draw.c src/win32/gdi32_text.c)
# Not a shim: no exports of its own.
set(GDI32_HOST_SOURCES src/win32/gdi32_hires.c src/win32/gdi32_terrain.c)
shim_exports(kernel32_exports KERNEL32.dll ${KERNEL32_SOURCES})
shim_exports(user32_exports USER32.dll ${USER32_SOURCES})
shim_exports(gdi32_exports GDI32.dll ${GDI32_SOURCES})
shim_exports(advapi32_exports ADVAPI32.dll src/win32/advapi32.c)
shim_exports(winmm_exports WINMM.dll src/win32/winmm.c)
shim_exports(dsound_exports DSOUND.dll src/win32/dsound.c)
shim_exports(ole32_exports ole32.dll src/win32/ole32.c)
shim_exports(dplayx_exports DPLAYX.dll src/win32/dplayx.c)
shim_exports(ddraw_exports DDRAW.dll src/win32/ddraw.c)

add_executable(chiron
  src/main.c
  src/install/install.c
  src/install/settings.c
  src/engine/base.c
  src/engine/code.c
  src/engine/game.c
  src/engine/hooks.c
  src/engine/map.c src/engine/mapgen.c
  src/engine/patches.c
  src/engine/production.c
  src/engine/quiet.c
  src/engine/sound.c
  src/engine/upkeep.c
  src/engine/soak.c
  src/engine/scene.c
  src/engine/artstate.c
  src/engine/social.c
  src/engine/faction.c
  src/engine/diplomacy.c
  src/engine/relations.c
  src/engine/strategy.c
  src/engine/build.c
  src/engine/veh.c
  src/engine/vehdraw.c
  src/engine/unittext.c
  src/engine/startup.c
  src/engine/score.c
  src/engine/tech.c
  src/engine/spot.c
  src/engine/council.c
  src/engine/path.c
  src/engine/palette.c src/engine/buffer.c
  src/engine/text.c
  src/engine/sprite.c
  src/engine/texture.c
  src/engine/bufobj.c
  src/engine/journal.c
  src/engine/bufimg.c
  src/engine/font.c
  src/engine/life.c
  src/engine/win.c
  src/engine/screen.c
  src/engine/button.c
  src/engine/scroll.c
  src/engine/menu.c
  src/engine/dialog.c
  src/engine/strings.c
  src/engine/edit.c
  src/engine/bufdraw.c
  src/engine/move.c
  src/engine/events.c
  src/engine/combat.c
  src/engine/ai.c
  src/engine/setup.c
  src/engine/probe.c
  src/engine/save.c
  src/engine/rules.c
  src/ui/pickwin.c
  src/ui/filebox.c
  src/ui/savedlg.c
  src/ui/replay.c
  src/ui/artload.c
  src/ui/alphamenu.c
  src/ui/picktech.c
  src/ui/selpart.c
  src/ui/prodpicker.c
  src/ui/infowin.c
  src/ui/famewin.c
  src/ui/monuwin.c
  src/ui/tutwin.c
  src/ui/prefwin.c
  src/ui/statuswin.c
  src/ui/councwin.c
  src/ui/credits.c
  src/ui/interlude.c
  src/ui/commlink.c
  src/ui/winmain.c
  src/ui/diplopop.c
  src/ui/socialwin.c
  src/ui/ratingwin.c
  src/ui/newtechwin.c
  src/ui/designwin.c
  src/ui/reportwin.c
  src/ui/reportif.c
  src/ui/battlewin.c
  src/ui/setupwin.c
  src/ui/setupdlg.c
  src/ui/scened.c
  src/ui/messagewin.c
  src/ui/planwin.c
  src/ui/datalink.c
  src/ui/help.c
  src/ui/basewin.c
  src/ui/mapwin.c
  src/ui/console.c
  src/ui/transitions.c
  src/ui/worldwin.c
  src/engine/phrase.c
  src/engine/monuments.c
  src/engine/turn.c
  src/ui/diplowin.c
  src/ui/maininterface.c
  src/ui/netmsg.c
  src/ui/popup.c
  src/ui/popups.c
  src/engine/prefs.c
  src/ui/numdlg.c
  src/ui/multiwin.c
  src/ui/frontend.c
  src/engine/vehanim.c
  src/ui/turnflow.c
  src/engine/flic.c
  src/engine/textfile.c
  src/ui/basepop.c
  src/engine/dlgwidget.c
  src/engine/winplumb.c
  src/ui/listui.c
  src/engine/soundeng.c
  src/engine/menuevt.c
  src/engine/tasks.c
  src/engine/graphicwin.c
  src/loader/pe.c
  src/loader/teb.c
  src/loader/thunks.c
  src/loader/modules.c
  src/win32/registry.c
  src/win32/path.c
  src/win32/handles.c
  src/win32/sdl_host.c
  src/win32/resample.c
  src/win32/advapi32.c
  src/win32/winmm.c
  src/win32/dsound.c
  src/win32/ole32.c
  src/win32/dplayx.c
  src/win32/ddraw.c
  ${KERNEL32_SOURCES}
  ${USER32_SOURCES}
  ${GDI32_SOURCES}
  ${GDI32_HOST_SOURCES}
  ${SHIM_EXPORT_SOURCES}
  src/engine/vecmath.c
  src/engine/model.c
  src/ui/filewidget.c
  src/engine/fileutil.c
  src/ui/colortables.c
  src/engine/caviar.c
  src/engine/checksum.c
  src/engine/eavideo.c
  src/engine/netwrap.c
  src/ui/movie.c
  src/engine/netsynch.c
  src/engine/jackalnet.c
  src/engine/eacontainer.c
  src/engine/arena.c
  src/engine/netgame.c
  src/ui/netsetup.c
  src/engine/nethandler.c
  src/engine/netconsole.c
  src/engine/jacknet_lib.c
  src/engine/netturn.c
  src/engine/statinit.c
  src/engine/eacodec.c
  src/engine/codecstate.c
  src/engine/lifestate.c
  src/ui/debugwin.c
  src/engine/zlib.c
  src/ui/uilife.c
  src/engine/helpers.c
  src/engine/bufshape.c
  src/ui/ddsetup.c
  src/engine/netopen.c
  src/ui/uilife2.c
  src/engine/jackdd.c
  src/engine/jackdd_life.c
  src/engine/cvrstate.c
  src/ui/uirec.c
  src/engine/startprobe.c
  src/engine/netlife.c
  src/engine/uncalled.c
  src/engine/jacksess.c
  src/engine/jacksess_life.c
  src/engine/smallfn.c
  src/engine/toolrec.c
  src/engine/jackvideo.c
  src/engine/jackvideo_life.c
  src/engine/logicrec.c
  src/engine/jacklobby.c
  src/engine/jacklobby_life.c)
target_include_directories(chiron PRIVATE src/win32)
target_link_libraries(chiron PRIVATE Threads::Threads PkgConfig::SDL2 PkgConfig::FREETYPE PkgConfig::FONTCONFIG m)

enable_testing()
add_subdirectory(tests)
