cmake_minimum_required(VERSION 3.10)
project(S4PPC C CXX)

# Path to the user's own game data (local.env, never committed).
set(S4_INSTALL_DIR "" CACHE PATH "Die Siedler IV Gold installation (Gfx/, Snd/, game.lib, ...)")
set(S4_LANGUAGE "german" CACHE STRING "Game language (german, english)")
option(S4_DEBUG_BUILD "Write S4PPC-Debug.log" ON)
option(S4_PROFILE "Build the frame profiler and write S4PROF.csv" OFF)
set_property(CACHE S4_LANGUAGE PROPERTY STRINGS german english)

if(NOT CMAKE_SYSTEM_NAME MATCHES "RetroPPC")
    message(FATAL_ERROR
        "Use a Retro68 toolchain: -DCMAKE_TOOLCHAIN_FILE=.../powerpc-apple-macos/cmake/retroppc.toolchain.cmake "
        "(the Linux host build is tools/host_run.sh)")
endif()

include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/SDL2Classic.cmake)

# The platform layer: the Windows and third-party APIs the original modules
# import (C/C++). host.c is the Linux host build's shell and stays out of
# this list (tools/host_run.sh reads it from here).
set(S4_PLATFORM_SOURCES
    Platform/s4_trace.c
    Platform/win32_file.c
    Platform/win32_msg.c
    Platform/win32_ini.c
    Platform/win32_misc.c
    Platform/win32_mapping.c
    Platform/gdi_text.c
    Platform/cursor.c
    Platform/ddraw.cpp
    Platform/dsound.cpp
    Platform/miles.c
    Platform/lua_alloc.c
)
# Lua 3.2.1 as released (lua.org, COPYRIGHT in its folder), the parts
# S4_Main.exe links: the core, the builtin functions, strlib and iolib
# (no mathlib, dblib or linit).
set(S4_LUA_SOURCES
    third_party/lua-3.2.1/src/lapi.c
    third_party/lua-3.2.1/src/lauxlib.c
    third_party/lua-3.2.1/src/lbuffer.c
    third_party/lua-3.2.1/src/lbuiltin.c
    third_party/lua-3.2.1/src/ldo.c
    third_party/lua-3.2.1/src/lfunc.c
    third_party/lua-3.2.1/src/lgc.c
    third_party/lua-3.2.1/src/llex.c
    third_party/lua-3.2.1/src/lmem.c
    third_party/lua-3.2.1/src/lobject.c
    third_party/lua-3.2.1/src/lparser.c
    third_party/lua-3.2.1/src/lstate.c
    third_party/lua-3.2.1/src/lstring.c
    third_party/lua-3.2.1/src/ltable.c
    third_party/lua-3.2.1/src/ltm.c
    third_party/lua-3.2.1/src/lundump.c
    third_party/lua-3.2.1/src/lvm.c
    third_party/lua-3.2.1/src/lzio.c
    third_party/lua-3.2.1/src/lib/lstrlib.c
    third_party/lua-3.2.1/src/lib/liolib.c
)
# libpng 1.0.6 and zlib 1.1.3 as released (licences in their folders),
# the read side RTComp.dll links for the player logos.
set(S4_PNG_SOURCES
    third_party/zlib-1.1.3/adler32.c
    third_party/zlib-1.1.3/crc32.c
    third_party/zlib-1.1.3/infblock.c
    third_party/zlib-1.1.3/infcodes.c
    third_party/zlib-1.1.3/inffast.c
    third_party/zlib-1.1.3/inflate.c
    third_party/zlib-1.1.3/inftrees.c
    third_party/zlib-1.1.3/infutil.c
    third_party/zlib-1.1.3/zutil.c
    third_party/libpng-1.0.6/png.c
    third_party/libpng-1.0.6/pngerror.c
    third_party/libpng-1.0.6/pngget.c
    third_party/libpng-1.0.6/pngmem.c
    third_party/libpng-1.0.6/pngread.c
    third_party/libpng-1.0.6/pngrio.c
    third_party/libpng-1.0.6/pngrtran.c
    third_party/libpng-1.0.6/pngrutil.c
    third_party/libpng-1.0.6/pngset.c
    third_party/libpng-1.0.6/pngtrans.c
)
# The reconstructed game (C++): S4_Main.exe and the Blue Byte engine DLLs,
# one file per original source file.
set(S4_GAME_SOURCES
    S4Main/Main/WinMain.cpp
    S4Main/Main/Framework.cpp
    S4Main/Main/GameStateHandler.cpp
    S4Main/Main/GameSettings.cpp
    S4Main/Main/GameStateEventHandle.cpp
    S4Main/GfxManager.cpp
    S4Main/Effects.cpp
    S4Main/StringEngineEx.cpp
    S4Main/ExtraCD.cpp
    S4Main/Main/States/StateMainMenu.cpp
    S4Main/Main/States/StateLocalType.cpp
    S4Main/Main/States/StateCampaign3X3.cpp
    S4Main/Main/States/StateCampaignDark.cpp
    S4Main/Main/States/StateLobbyMapSettings.cpp
    S4Main/Main/States/StateLobbyGameSettings.cpp
    S4Main/CGameType.cpp
    S4Main/Main/RandomMap.cpp
    S4Main/Main/States/StateMDRandomMapParameters.cpp
    S4Main/Net/Fsm.cpp
    S4Main/Net/GameHost.cpp
    S4Main/Net/NetworkEngine.cpp
    S4Main/Main/ShowHtml.cpp
    S4Main/ExeData.cpp
    S4Main/Main/States/StateCredits.cpp
    S4Main/Main/States/StateSlideshow.cpp
    S4Main/Main/States/StateLoadGame.cpp
    S4Main/Main/States/StateMessageBox.cpp
    S4Main/Main/States/StateLoadType.cpp
    S4Main/Main/States/StateBriefing.cpp
    S4Main/Main/States/StateTutorial.cpp
    S4Main/Main/States/StateGame.cpp
    S4Main/Main/InputProcessor.cpp
    S4Main/MapFile.cpp
    S4Main/GameChunkGeneral.cpp
    S4Main/Gui/GameGui.cpp
    S4Main/Script/GameScriptManager.cpp
    S4Main/Script/ScriptTutorial.cpp
    S4Main/Script/ScriptObjects.cpp
    S4Main/Main/TextBox.cpp
    S4Main/Main/CampaignProgress.cpp
    S4Main/Main/SoundManager.cpp
    S4Main/MapObjects/MapObjectMgr.cpp
    S4Main/MapObjects/DecoObject.cpp
    S4Main/MapObjects/Tree.cpp
    S4Main/MapObjects/Stone.cpp
    S4Main/MapObjects/Building/Building.cpp
    S4Main/MapObjects/Settler/Settler.cpp
    S4Main/MapObjects/Settler/SettlerMgr.cpp
    S4Main/MapObjects/Vehicle/Vehicle.cpp
    S4Main/MapObjects/Vehicle/VehicleMgr.cpp
    S4Main/MapObjects/Settler/SettlerRole.cpp
    S4Main/MapObjects/Settler/PioneerRole.cpp
    S4Main/MapObjects/Settler/GeologistRole.cpp
    S4Main/MapObjects/Settler/SoldierRole.cpp
    S4Main/MapObjects/Settler/CarrierRole.cpp
    S4Main/MapObjects/Settler/WorkerRoles.cpp
    S4Main/MapObjects/Settler/TowerRoles.cpp
    S4Main/MapObjects/Settler/JobInfo.cpp
    S4Main/Pathing/Walking.cpp
    S4Main/Pathing/Fogging.cpp
    S4Main/Pathing/Tiling.cpp
    S4Main/Pathing/TilesAndLinks.cpp
    S4Main/Pathing/AStarTiling.cpp
    S4Main/MapObjects/Pile/Pile.cpp
    S4Main/MapObjects/Animal/Animal.cpp
    S4Main/MapObjects/Animal/AnimalMgr.cpp
    S4Main/Economy/EcoSector.cpp
    S4Main/AI/AI_ResourceMap.cpp
    BaseLib/Unpacker.cpp
    BaseLib/LibManager.cpp
    BaseLib/FileEx.cpp
    BaseLib/ConfigManager/ConfigFile.cpp
    Engines/BB_Support/BBSupport.cpp
    Engines/EventEngine/EventEngine.cpp
    Engines/SoundEngine/SoundEngine.cpp
    Engines/MapAccess/MapAccess.cpp
    Engines/MapGenerator/MapGenerator.cpp
    Engines/GuiEngine2/GuiEngine.cpp
    Engines/RTComp/RTComp.cpp
    # Stand-in until GfxEngine.dll is reconstructed (GUI-only mode).
    Engines/GfxEngine/GfxEngine.cpp
    Engines/GfxEngine/Landscape.cpp
    Engines/GfxEngine/MiniMap.cpp
    Engines/GfxEngine/Objects.cpp
    # Stand-ins for what is not reconstructed yet.
    S4Main/Unported.cpp
)

# Quoted includes only for game headers (-iquote), so Mac headers never
# resolve to game headers of the same name; the Win32 stand-ins come last.
set(S4_INCLUDE_OPTIONS
    "-iquote;${CMAKE_CURRENT_SOURCE_DIR}"
    "-iquote;${CMAKE_CURRENT_SOURCE_DIR}/S4Main"
    "-iquote;${CMAKE_CURRENT_SOURCE_DIR}/Engines"
    "-iquote;${CMAKE_CURRENT_SOURCE_DIR}/Platform"
    "-iquote;${CMAKE_CURRENT_SOURCE_DIR}/third_party/lua-3.2.1/include"
    "-iquote;${CMAKE_CURRENT_SOURCE_DIR}/third_party/libpng-1.0.6"
    "-iquote;${CMAKE_CURRENT_SOURCE_DIR}/third_party/zlib-1.1.3"
    "-idirafter;${CMAKE_CURRENT_SOURCE_DIR}/Platform/win32-include"
    # lapi.h (the script manager compares Lua objects)
    "-idirafter;${CMAKE_CURRENT_SOURCE_DIR}/third_party/lua-3.2.1/src")
set_source_files_properties(${S4_PLATFORM_SOURCES} Platform/sdl.c Platform/colorcheck.c Platform/rave_mac.c Platform/s4_autotest.c Platform/s4_prof.c PROPERTIES
    COMPILE_OPTIONS "${S4_INCLUDE_OPTIONS};-std=gnu99;-Wall;-Wextra;-Wno-unused-parameter")
# The COM interfaces of DirectDraw and DirectSound are C++.
set_source_files_properties(Platform/ddraw.cpp Platform/dsound.cpp PROPERTIES
    COMPILE_OPTIONS "${S4_INCLUDE_OPTIONS};-std=gnu++98;-Wall;-Wextra;-Wno-unused-parameter")
# minimp3 (CC0) is compiled inside miles.c; its code mixes signed types.
set_source_files_properties(Platform/miles.c PROPERTIES
    COMPILE_OPTIONS "${S4_INCLUDE_OPTIONS};-std=gnu99;-O3;-Wall;-Wno-unused-parameter;-Wno-sign-compare")
set_source_files_properties(${S4_LUA_SOURCES} PROPERTIES
    COMPILE_OPTIONS "-iquote;${CMAKE_CURRENT_SOURCE_DIR}/third_party/lua-3.2.1/include;-iquote;${CMAKE_CURRENT_SOURCE_DIR}/third_party/lua-3.2.1/src;-std=gnu89;-O2;-w")
set_source_files_properties(${S4_PNG_SOURCES} PROPERTIES
    COMPILE_OPTIONS "-iquote;${CMAKE_CURRENT_SOURCE_DIR}/third_party/zlib-1.1.3;-std=gnu89;-O2;-w")
# Lua's allocations go to Platform/lua_alloc.c (Retro68's malloc is a
# NewPtr per block, too slow for Lua's many small blocks).
set_source_files_properties(third_party/lua-3.2.1/src/lmem.c PROPERTIES
    COMPILE_DEFINITIONS "malloc=S4LuaMalloc;realloc=S4LuaRealloc;free=S4LuaFree")
# The game is MSVC 6 C++ (Latin-1 strings, 16-bit wchar_t, exceptions).
set_source_files_properties(${S4_GAME_SOURCES} PROPERTIES
    COMPILE_OPTIONS "${S4_INCLUDE_OPTIONS};-std=gnu++98;-fshort-wchar;-finput-charset=ISO-8859-1;-Wall;-Wno-unused-parameter;-Wno-stringop-truncation")

add_application(S4PPC
    ${S4_PLATFORM_SOURCES}
    Platform/sdl.c
    Platform/colorcheck.c
    Platform/rave_mac.c
    Platform/s4_autotest.c
    Platform/s4_prof.c
    Platform/sdl2_gl_stub.c
    ${S4_LUA_SOURCES}
    ${S4_PNG_SOURCES}
    ${S4_GAME_SOURCES}
    Platform/s4_mac.r
    Platform/s4_icon.r
    CREATOR SIED
)
# The Finder icon (Platform/s4_icon.r, the program icon of S4_Main.exe) only
# shows when the file's hasBundle flag is set; Retro68's Rez writes 0.
find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_custom_command(TARGET S4PPC_APPL POST_BUILD
    COMMAND "${Python3_EXECUTABLE}" -I "${CMAKE_CURRENT_SOURCE_DIR}/../tools/set_bundle_bit.py"
            "${CMAKE_CURRENT_BINARY_DIR}/S4PPC.bin"
    VERBATIM)
set_target_properties(S4PPC PROPERTIES
    COMPILE_OPTIONS "-O2;-ffunction-sections"
    LINK_FLAGS "-Wl,-gc-sections"
)
target_link_sdl2_classic(S4PPC)
# HideMenuBar/ShowMenuBar (MenusLib, Mac OS 8.5 and later); the Display
# Manager for display_mode=switch (DisplayLib).
target_link_libraries(S4PPC MenusLib DisplayLib AppearanceLib)
# QuickDraw 3D RAVE for the hardware landscape (Platform/rave_mac.c),
# imported weakly: the universal import library's member renamed to
# "<library>__weak.o", which MakePEF turns into a weak import, so Macs
# without QuickDraw 3D start and use the software renderer.
find_library(S4_RAVE_IMPORT QuickDraw3DRAVELib)
set(S4_RAVE_WEAK "${CMAKE_CURRENT_BINARY_DIR}/rave-weak/libQuickDraw3DRAVEWeak.a")
add_custom_command(OUTPUT "${S4_RAVE_WEAK}"
    COMMAND ${CMAKE_COMMAND} -E remove_directory "${CMAKE_CURRENT_BINARY_DIR}/rave-weak"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/rave-weak"
    COMMAND sh -c "cd rave-weak && \"$0\" x \"$1\" && for f in *.o; do mv \"$f\" \"\${f%.o}__weak.o\"; done && \"$0\" rcs libQuickDraw3DRAVEWeak.a *__weak.o"
            "${CMAKE_AR}" "${S4_RAVE_IMPORT}"
    DEPENDS "${S4_RAVE_IMPORT}"
    WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    VERBATIM)
add_custom_target(S4RaveWeak DEPENDS "${S4_RAVE_WEAK}")
add_dependencies(S4PPC S4RaveWeak)
target_link_libraries(S4PPC "${S4_RAVE_WEAK}")
string(TOUPPER "${S4_LANGUAGE}" S4_LANGUAGE_UPPER)
target_compile_definitions(S4PPC PRIVATE S4_LANGUAGE_${S4_LANGUAGE_UPPER}=1)
if(S4_PROFILE)
    target_compile_definitions(S4PPC PRIVATE S4_PROFILE=1)
endif()
if(S4_DEBUG_BUILD)
    target_compile_definitions(S4PPC PRIVATE S4_DEBUG_BUILD=1)
endif()

# "S4PPC Bundle": the application with the installed game (without the
# Windows programs; Manual/ stays: the main menu opens its PDF and HTML). Built from the user's own files; never committed.
if(S4_INSTALL_DIR)
    set(S4_BUNDLE_DIR "${CMAKE_CURRENT_BINARY_DIR}/S4PPC Bundle")
    set(S4_BUNDLE_STAMP "${S4_BUNDLE_DIR}/.bundle-complete")
    add_custom_command(
        OUTPUT "${S4_BUNDLE_STAMP}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${S4_BUNDLE_DIR}"
        COMMAND "${CMAKE_COMMAND}" -E copy_directory "${S4_INSTALL_DIR}" "${S4_BUNDLE_DIR}"
        COMMAND "${CMAKE_COMMAND}" -E remove_directory "${S4_BUNDLE_DIR}/Exe"
        COMMAND "${CMAKE_COMMAND}" -E remove_directory "${S4_BUNDLE_DIR}/Editor"
        COMMAND "${CMAKE_COMMAND}" -E touch "${S4_BUNDLE_STAMP}"
        VERBATIM
    )
    # The language index of the bundle's read-only Config/MiscData1.cfg
    # (the game reads Language there; 1 = German, 0 = English).
    if(S4_LANGUAGE STREQUAL "english")
        set(S4_LANGUAGE_ID 0)
    else()
        set(S4_LANGUAGE_ID 1)
    endif()
    add_custom_command(
        OUTPUT "${S4_BUNDLE_DIR}/.language-${S4_LANGUAGE_ID}"
        COMMAND "${CMAKE_COMMAND}" -DFILE=${S4_BUNDLE_DIR}/Config/MiscData1.cfg -DLANGUAGE=${S4_LANGUAGE_ID}
                -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/SetLanguage.cmake"
        COMMAND "${CMAKE_COMMAND}" -E touch "${S4_BUNDLE_DIR}/.language-${S4_LANGUAGE_ID}"
        DEPENDS "${S4_BUNDLE_STAMP}"
        VERBATIM
    )
    # Arial for GDI text (tools/make_fonts.py, Liberation Sans, OFL).
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    add_custom_command(
        OUTPUT "${S4_BUNDLE_DIR}/S4Fonts.dat"
        COMMAND "${Python3_EXECUTABLE}" -I "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_fonts.py" "${S4_BUNDLE_DIR}/S4Fonts.dat"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_fonts.py" "${S4_BUNDLE_STAMP}"
        VERBATIM
    )
    # The mouse pointers from the user's own GfxEngine.dll (Exe/ is left
    # out of the bundle, so before the bundle drops it).
    add_custom_command(
        OUTPUT "${S4_BUNDLE_DIR}/S4Cursors.dat"
        COMMAND "${Python3_EXECUTABLE}" -I "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_cursors.py"
                "${S4_INSTALL_DIR}/Exe/GfxEngine.dll" "${S4_BUNDLE_DIR}/S4Cursors.dat"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_cursors.py" "${S4_BUNDLE_STAMP}"
        VERBATIM
    )
    # Tables the original keeps in its executable, from the user's own
    # S4_Main.exe and GfxEngine.dll (S4Main/ExeData.cpp).
    add_custom_command(
        OUTPUT "${S4_BUNDLE_DIR}/S4ExeData.dat"
        COMMAND "${Python3_EXECUTABLE}" -I "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_exedata.py"
                "${S4_INSTALL_DIR}/Exe/S4_Main.exe" "${S4_INSTALL_DIR}/Exe/GfxEngine.dll"
                "${S4_BUNDLE_DIR}/S4ExeData.dat"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_exedata.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/../tools/gfx_ctor.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/../tools/lua_tables.py" "${S4_BUNDLE_STAMP}"
        VERBATIM
    )
    add_custom_target(S4PPC_BUNDLE ALL
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "${CMAKE_CURRENT_BINARY_DIR}/S4PPC.bin" "${S4_BUNDLE_DIR}/S4PPC.bin"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/options.cfg" "${S4_BUNDLE_DIR}/options.cfg"
        DEPENDS "${S4_BUNDLE_STAMP}" "${S4_BUNDLE_DIR}/S4Fonts.dat" "${S4_BUNDLE_DIR}/S4Cursors.dat"
                "${S4_BUNDLE_DIR}/S4ExeData.dat"
                "${S4_BUNDLE_DIR}/.language-${S4_LANGUAGE_ID}" S4PPC_APPL
        VERBATIM
    )
endif()
