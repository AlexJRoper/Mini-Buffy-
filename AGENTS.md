# Buffy display state

Buffy is the OLED face on the desk. A bridge on this Mac reads
`~/Library/Application Support/Buffy/buffy_state.json` and sends the state,
model and time to the board. Keep the state current yourself; the user must
never pick a mode.

The Freebuff tool hooks keep the face in `thinking` while a tool runs. They
cannot see the end of a turn, so the bridge never guesses `done`. Write
`done` yourself when the turn is complete and checked. Freebuff sends no hook
for its question tool, so write `waiting` just before you call it. The bridge
keeps that face while the question is open. After the answer, the next tool
call writes `thinking`; if you reply with text only, write `thinking` first.

Write the file from the terminal, because it sits outside the project:

    printf '%s' '{"state":"thinking"}' > "$HOME/Library/Application Support/Buffy/buffy_state.json"

- Before the first tool call of a turn: `thinking`
- When you need the user's answer: `waiting`, just before the question tool
- After the answer: `thinking` (or let the next tool call do it)
- When a build or test fails: `error`
- When the request is complete and checked: `done`

Valid states: `idle`, `thinking`, `waiting`, `error`, `done`.
A quiet `thinking` face returns to `idle` after 45 seconds with no write or
tool call. The `done` checks stay for 10 seconds, then the face returns to idle.
Every write to this file counts as new activity, even when the bytes are the
same as before.
