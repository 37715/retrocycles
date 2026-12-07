# Local turn-order reproduction analysis

The copied diagnostic contains 36 events. All 17 turn presses were forwarded with delayed=0, menu=0, turn_memory=3 and predict_objects=1. Both direction delays were 0.1 seconds. The first two records are menu key releases, not riding inputs.

## First example

Press rows5,6,7,8,12,15,16,17 are R L L L R L L R. Cycle-time snapshots:0.674266,0.695528,0.697288,0.743304,0.840418,1.123361,1.123803,1.192520. Counter grows from 2 before this example to 10 before the next: all 8 complete in expected order.

## Queued second example

Press rows21,22,23,24,28,31,32,33 are also R L L L R L L R. Cycle-time snapshots:2.150367,2.150367,2.150367,2.198555,2.300310,2.406813,2.442211,2.507292.

Correct FIFO would never need more than 4 pending turns for these timestamps. The first R executes at2.150367. Subsequent observed turns occur at2.250452,2.350452,2.450452,2.550711. The fourth queued turn should be R. Instead row34 shows counter15,winding1, having previously shown counter14,winding2: it turned left again. Raw input order and queue overflow alone do not explain this.

## Isolated cause

The real source computes a deadline using float arithmetic which GCC 14/x86 can retain in x87 extended precision. TimestepCore receives/stores a 32-bit float. A later DoTurn recomputes the deadline and can see it as fractionally greater than the stored time. DoTurn then refuses the exact-time attempt and requeues the turn; the old caller unconditionally pops the queue front. This rotates or cancels queued commands.

The compiled source-derived regression reproduces this with the recorded timestamps. Stock first: RLLLRLLR. Current first: RLLLRLLR. Stock second: RLLLLLRR. Current second: RLLLRLLR. The full tail in that regression is an isolated reproduction; the live trace itself ends before all pending turns execute.

The repair removes the queue front only after a successful turn. A refused retry reverses only its enqueue/cancellation side effect, preserving the exact original queue for retry. Normal input enqueue policy, settings, delays, physics and prediction stay unchanged. Movement source outside this pending-drain block remains identical to pinned stock.
