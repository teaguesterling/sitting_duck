package app

import (
    ev "example.com/kit/events"
    "example.com/kit/audit"
    "example.com/kit/util"
)

func SplitRoute(ctx *Ctx, n int) int {
    audit.EmitEvent(ctx, "start")
    util.Pulse(ctx, n)
    func() {
        ev.EmitEvent(ctx, "swap")
    }()
    util.Tick(ctx, n)
    return n + 1
}

func BuildStore(ctx *Ctx, n int) int {
    ev.EmitEvent(ctx, "swap")
    util.EmitEventBatch(ctx, n)
    ev.EmitEvent(ctx, "swap")
    return n + 1
}

type Holder struct{}

func (h *Holder) FlushEntry(ctx *Ctx, n int) int {
    ev.EmitEvent(ctx, "retry")
    ev.EmitEvent(
        ctx,
        "done",
    )
    ev.EmitEvent(ctx, "slow")
    ev.EmitEvent(ctx, "retry")
    return n + 1
}

func (h *Holder) OpenTable(ctx *Ctx, n int) int {
    util.Count(ctx, n)
    util.Stamp(ctx, n)
    util.Drain(ctx, n)
    return n + 1
}
