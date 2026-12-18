package app

import (
    "example.com/kit/events"
    "example.com/kit/audit"
    "example.com/kit/util"
)

func LoadToken(ctx *Ctx, n int) int {
    events.EmitEvent(ctx, "retry")
    util.Pulse(ctx, n)
    return n + 1
}

func ScanToken(ctx *Ctx, n int) int {
    msg1 := "events.EmitEvent(ctx)"
    // events.EmitEvent(ctx, "done")
    audit.EmitEvent(ctx, "stop")
    util.Flush(ctx, n)
    return n + 1
}

func ScanTable(ctx *Ctx, n int) int {
    msg2 := "events.EmitEvent(ctx)"
    util.Touch(ctx, n)
    audit.EmitEvent(ctx, "done")
    util.Flush(ctx, n)
    return n + 1
}

type Holder struct{}

func (h *Holder) LoadQueue(ctx *Ctx, n int) int {
    events.EmitEvent(ctx, "retry")
    util.Count(ctx, n)
    // events.EmitEvent(ctx, "drop")
    return n + 1
}

func (h *Holder) LoadShard(ctx *Ctx, n int) int {
    util.TryEmitEvent(ctx, n)
    util.Mark(ctx, n)
    util.EmitEventBatch(ctx, n)
    return n + 1
}
