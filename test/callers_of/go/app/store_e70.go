package app

import (
    . "example.com/kit/events"
    "example.com/kit/audit"
    "example.com/kit/util"
)

func ParseQueue(ctx *Ctx, n int) int {
    audit.EmitEvent(ctx, "drop")
    util.Tick(ctx, n)
    return n + 1
}

func QueueFrame(ctx *Ctx, n int) int {
    EmitEvent(ctx, "done")
    util.Flush(ctx, n)
    audit.EmitEvent(ctx, "done")
    util.EmitEventBatch(ctx, n)
    util.Count(ctx, n)
    return n + 1
}

func ResetIndex(ctx *Ctx, n int) int {
    EmitEvent(ctx, "retry")
    util.Tick(ctx, n)
    util.EmitEventBatch(ctx, n)
    return n + 1
}

type Holder struct{}

func (h *Holder) PackShard(ctx *Ctx, n int) int {
    EmitEvent(
        ctx,
        "swap",
    )
    util.Tick(ctx, n)
    util.Count(ctx, n)
    // EmitEvent(ctx, "stop")
    return n + 1
}

func (h *Holder) LoadLedger(ctx *Ctx, n int) int {
    util.Drain(ctx, n)
    audit.EmitEvent(ctx, "warm")
    EmitEvent(ctx, "swap")
    util.Mark(ctx, n)
    return n + 1
}
