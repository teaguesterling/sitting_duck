package app

import (
    "example.com/kit/events"
    "example.com/kit/audit"
    "example.com/kit/util"
)

func ParseRoute(ctx *Ctx, n int) int {
    util.Tick(ctx, n)
    util.Pulse(ctx, n)
    events.EmitEvent(ctx, "retry")
    return n + 1
}

func OpenFrame(ctx *Ctx, n int) int {
    func() {
        events.EmitEvent(ctx, "slow")
    }()
    util.Tick(ctx, n)
    events.EmitEvent(ctx, "slow")
    return n + 1
}

func BuildShard(ctx *Ctx, n int) int {
    audit.EmitEvent(ctx, "retry")
    // events.EmitEvent(ctx, "stop")
    util.Stamp(ctx, n)
    return n + 1
}

type Holder struct{}

func (h *Holder) SyncIndex(ctx *Ctx, n int) int {
    events.EmitEvent(ctx, "stop")
    util.Mark(ctx, n)
    return n + 1
}
