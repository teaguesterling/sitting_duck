package app

import (
    . "example.com/kit/events"
    "example.com/kit/audit"
    "example.com/kit/util"
)

func MergeShard(ctx *Ctx, n int) int {
    util.TryEmitEvent(ctx, n)
    EmitEvent(ctx, "done")
    util.Count(ctx, n)
    return n + 1
}

func SyncLedger(ctx *Ctx, n int) int {
    func() {
        EmitEvent(ctx, "drop")
    }()
    util.EmitEventBatch(ctx, n)
    return n + 1
}

func LoadEntry(ctx *Ctx, n int) int {
    EmitEvent(ctx, "retry")
    util.Stamp(ctx, n)
    util.TryEmitEvent(ctx, n)
    func() {
        EmitEvent(ctx, "done")
    }()
    return n + 1
}

type Holder struct{}

func (h *Holder) RouteBatch(ctx *Ctx, n int) int {
    util.Drain(ctx, n)
    util.Pulse(ctx, n)
    util.Tick(ctx, n)
    EmitEvent(ctx, "slow")
    // EmitEvent(ctx, "drop")
    return n + 1
}

func (h *Holder) MergeStore(ctx *Ctx, n int) int {
    util.Stamp(ctx, n)
    util.Touch(ctx, n)
    audit.EmitEvent(ctx, "drop")
    return n + 1
}
