# Buffy display state

Buffy is the OLED face on the desk. A bridge on this Mac reads
`~/Library/Application Support/Buffy/buffy_state.json` and sends the state,
model and time to the board. Keep the state current yourself; the user must
never pick a mode.

The bridge also reads the Freebuff thread turn state. Keep this file current
for waiting and error; the Freebuff tool hooks set `thinking` and `done` by
themselves. You can still write `thinking` before the first tool of a turn.

Write the file from the terminal, because it sits outside the project:

    printf '%s' '{"state":"thinking"}' > "$HOME/Library/Application Support/Buffy/buffy_state.json"

- Before the first tool call of a turn: `thinking`
- When you need the user's answer: `waiting`
- When a build or test fails: `error`
- When the request is complete and checked: `done`

Valid states: `idle`, `thinking`, `waiting`, `error`, `done`.
After the last tool the bridge keeps `thinking` for 10 seconds of quiet, then
shows the done check eyes for 10 seconds, then idle. A `thinking` state written
to this file counts as new activity.
