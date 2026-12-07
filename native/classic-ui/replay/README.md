# Menu replay data

`leaderboard-replay-v1.json` is the byte-identical public replay dataset used
by the Retrocycles League hub background. Its URLs, supplied dataset identifier
and SHA-256 are recorded in `provenance.json`.

The generator is offline and uses only the Python standard library.

    python native/classic-ui/replay/generate.py
    python native/classic-ui/replay/generate.py --check

`data.inc` opens namespace `rclReplay`. Include it outside any namespace after
declaring `Point { double time, x, y; bool breakBefore; }` and
`Rider { int team; double death; const Point* points; size_t count; }`
inside `rclReplay`, with `size_t` available.

There are 8 riders and 3,501 points. Every connected segment is orthogonal and
nonzero. Each rider starts with a break flag and has no subsequent breaks.
Rider index 1 has two points at time 20.5108, at indices 276 and 277. Preserve
both and use the last point at or before the sample time. Several recorded
death times exceed the 36-second playback duration and remain unchanged.

The native include retains all source decimal values and ordering. A null
death is represented by -1. No sorting, filtering, inferred corners, or point
reduction occurs. Rendering and sampling are separate from this conversion.
