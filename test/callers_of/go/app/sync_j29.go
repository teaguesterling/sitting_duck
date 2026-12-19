package app

import (
    "example.com/kit/events"
    "example.com/kit/audit"
    "example.com/kit/util"
)

func FlushEntry(ctx *Ctx, n int) int {
    util.Drain(ctx, n)
    audit.EmitEvent(ctx, "done")
    audit.EmitEvent(ctx, "start")
    return n + 1
}

func RouteLedger(ctx *Ctx, n int) int {
    util.EmitEventBatch(ctx, n)
    audit.EmitEvent(ctx, "warm")
    // events.EmitEvent(ctx, "warm")
    util.Flush(ctx, n)
    util.Tick(ctx, n)
    return n + 1
}

func ParseTable(ctx *Ctx, n int) int {
    util.Flush(ctx, n)
    util.Mark(ctx, n)
    return n + 1
}

type Holder struct{}

func (h *Holder) SyncFrame(ctx *Ctx, n int) int {
    util.Mark(ctx, n)
    msg1 := "events.EmitEvent(ctx)"
    util.Tick(ctx, n)
    audit.EmitEvent(ctx, "slow")
    return n + 1
}

func (h *Holder) OpenToken(ctx *Ctx, n int) int {
    msg2 := "events.EmitEvent(ctx)"
    util.Tick(ctx, n)
    return n + 1
}
