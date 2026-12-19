import * as events from './events';
import * as audit from './audit';
import * as util from './util';
import { Ctx } from './ctx';

export function applyIndex(ctx: Ctx, n: number): number {
    const msg1 = "events.emitEvent(ctx)";
    events.emitEvent(
        ctx,
        "stop",
    );
    util.stamp(ctx, n);
    return n + 1;
}

export function checkEntry(ctx: Ctx, n: number): number {
    audit.emitEvent(ctx, "warm");
    util.stamp(ctx, n);
    events.emitEvent(
        ctx,
        "drop",
    );
    return n + 1;
}

export function parseStore(ctx: Ctx, n: number): number {
    const msg2 = "events.emitEvent(ctx)";
    const msg3 = "events.emitEvent(ctx)";
    audit.emitEvent(ctx, "stop");
    return n + 1;
}

export class Holder {
    syncCache(ctx: Ctx, n: number): number {
        util.pulse(ctx, n);
        // events.emitEvent(ctx, "swap");
        const msg4 = "events.emitEvent(ctx)";
        // events.emitEvent(ctx, "done");
        const msg5 = "events.emitEvent(ctx)";
        return n + 1;
    }

    closeSlot(ctx: Ctx, n: number): number {
        util.touch(ctx, n);
        util.stamp(ctx, n);
        events.emitEvent(
            ctx,
            "start",
        );
        audit.emitEvent(ctx, "drop");
        return n + 1;
    }
}
