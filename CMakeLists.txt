cmake_minimum_required(VERSION 3.16)
project(NextGenOpenWorld VERSION 0.7.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

option(NGOW_BUILD_TESTS "Build unit tests" ON)
option(NGOW_WARNINGS_AS_ERRORS "Treat warnings as errors" OFF)

set(NGOW_SDL2_ROOT "" CACHE PATH "Prebuilt SDL2 (include/, lib/, bin/) - skips find_package, used for cross builds")
set(NGOW_SDL2_SOURCE "" CACHE PATH "SDL2 source tree to build in-tree (used for Android)")
if(ANDROID)
  set(NGOW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
  if(NOT NGOW_SDL2_SOURCE)
    message(FATAL_ERROR "Android builds need -DNGOW_SDL2_SOURCE=<SDL2 source dir> (see Tools/build_android.py)")
  endif()
  set(SDL_SHARED ON CACHE BOOL "" FORCE)
  set(SDL_STATIC OFF CACHE BOOL "" FORCE)
  set(SDL_TEST OFF CACHE BOOL "" FORCE)
  add_subdirectory(${NGOW_SDL2_SOURCE} sdl2 EXCLUDE_FROM_ALL)
elseif(NGOW_SDL2_ROOT)
  add_library(SDL2::SDL2 SHARED IMPORTED)
  set_target_properties(SDL2::SDL2 PROPERTIES
    INTERFACE_INCLUDE_DIRECTORIES "${NGOW_SDL2_ROOT}/include/SDL2"
    IMPORTED_IMPLIB "${NGOW_SDL2_ROOT}/lib/libSDL2.dll.a"
    IMPORTED_LOCATION "${NGOW_SDL2_ROOT}/bin/SDL2.dll")
  add_library(SDL2::SDL2main STATIC IMPORTED)
  set_target_properties(SDL2::SDL2main PROPERTIES IMPORTED_LOCATION "${NGOW_SDL2_ROOT}/lib/libSDL2main.a")
else()
  find_package(SDL2 REQUIRED)
endif()
if(NOT ANDROID)
  find_package(OpenGL REQUIRED)
endif()
find_package(Threads REQUIRED)

# Core library: everything except the executable entry point (so tests can link it).
add_library(ngow_core STATIC
  Engine/Render/GLFuncs.cpp
  Engine/ThirdParty/stb_image.cpp
  Engine/Render/RendererGL33.cpp
  $<IF:$<BOOL:${ANDROID}>,Engine/Render/RendererLegacyStub.cpp,Engine/Render/RendererLegacyGL.cpp>
  Platform/PlatformSDL.cpp
  Physics/Collision.cpp
  World/City.cpp
  World/Environment.cpp
  Vehicles/Vehicle.cpp
  Characters/Character.cpp
  AI/Traffic.cpp
  AI/Pedestrians.cpp
  AI/Police.cpp
  AI/Wildlife.cpp
  Missions/Missions.cpp
  Audio/Audio.cpp
  UI/Hud.cpp
  Game/World.cpp
  Game/Settings.cpp
  Game/SaveGame.cpp
  Game/Game.cpp
)
target_include_directories(ngow_core PUBLIC ${CMAKE_SOURCE_DIR})
if(TARGET SDL2::SDL2)
  target_link_libraries(ngow_core PUBLIC SDL2::SDL2)
else()
  target_include_directories(ngow_core PUBLIC ${SDL2_INCLUDE_DIRS})
  target_link_libraries(ngow_core PUBLIC ${SDL2_LIBRARIES})
endif()
if(ANDROID)
  target_link_libraries(ngow_core PUBLIC GLESv3 EGL log android Threads::Threads)
else()
  target_link_libraries(ngow_core PUBLIC OpenGL::GL Threads::Threads)
endif()
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT ANDROID)
  target_compile_options(ngow_core PUBLIC -include ${CMAKE_SOURCE_DIR}/Engine/Core/GlibcCompat.h)
endif()
if(WIN32)
  target_compile_definitions(ngow_core PUBLIC NOMINMAX WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS)
endif()

if(MSVC)
  target_compile_options(ngow_core PRIVATE /W3 /utf-8)
else()
  target_compile_options(ngow_core PRIVATE -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers)
  if(NGOW_WARNINGS_AS_ERRORS)
    target_compile_options(ngow_core PRIVATE -Werror)
  endif()
endif()

if(ANDROID)
  # SDL's Java activity loads libSDL2.so and then libmain.so and calls SDL_main().
  add_library(main SHARED Game/main.cpp)
  target_link_libraries(main PRIVATE ngow_core)
  return()
endif()
add_executable(NextGenOpenWorld Game/main.cpp)
target_link_libraries(NextGenOpenWorld PRIVATE ngow_core)
if(TARGET SDL2::SDL2main)
  if(MINGW)
    target_link_libraries(NextGenOpenWorld PRIVATE mingw32 SDL2::SDL2main SDL2::SDL2)
  else()
    target_link_libraries(NextGenOpenWorld PRIVATE SDL2::SDL2main)
  endif()
endif()
if(WIN32 AND NGOW_SDL2_ROOT)
  add_custom_command(TARGET NextGenOpenWorld POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${NGOW_SDL2_ROOT}/bin/SDL2.dll" $<TARGET_FILE_DIR:NextGenOpenWorld>)
endif()
if(WIN32)
  set_target_properties(NextGenOpenWorld PROPERTIES WIN32_EXECUTABLE ON)
endif()

if(NGOW_BUILD_TESTS)
  enable_testing()
  add_executable(ngow_tests Tests/tests.cpp)
  target_link_libraries(ngow_tests PRIVATE ngow_core)
  add_test(NAME unit_tests COMMAND ngow_tests)
  add_test(NAME simulation_selftest COMMAND NextGenOpenWorld --selftest=150)
endif()

install(TARGETS NextGenOpenWorld RUNTIME DESTINATION bin)
install(DIRECTORY Assets/Textures Assets/Models DESTINATION bin/Assets)
install(FILES README.md INSTALLATION.md PLATFORM_SUPPORT.md DESTINATION share/doc/nextgen-open-world OPTIONAL)
