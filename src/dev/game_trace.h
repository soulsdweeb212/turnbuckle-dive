/* The game trace (src/dev/game_trace.c; the "trace" preset, TD_GAME_TRACE). C only. */
#ifndef TD_GAME_TRACE_H
#define TD_GAME_TRACE_H

/* Writes what the trace noted to its file, once; the trace also writes it when the program exits. A program that
 * ends with _Exit, which leaves out the exit handlers (the developer boot), calls it first. */
void game_trace_write(void);

/* While on, the trace notes nothing: the Move Viewer runs the game's code for a scene of its own
 * (src/dev/move_viewer_game.c), which is not part of the game's run. */
void game_trace_pause(int on);

#endif
