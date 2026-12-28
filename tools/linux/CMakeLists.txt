# One optional executable for the direct-load scene player. The parent directory
# adds this subdirectory only when the system SDL2 CONFIG package is present.
# No CTest test is registered here; the player has a separate evidence lane.
add_executable(dreamblast-player
  dreamblast_player.c
  player_sdl.c
  player_selftest.c)
target_link_libraries(dreamblast-player PRIVATE
  Dreamblast::Core
  Dreamblast::elf
  SDL2::SDL2)
target_compile_definitions(dreamblast-player PRIVATE SDL_MAIN_HANDLED
  DB_PLAYER_VERSION="${PROJECT_VERSION}")
target_include_directories(dreamblast-player PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
db_strict(dreamblast-player)
install(TARGETS dreamblast-player RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
