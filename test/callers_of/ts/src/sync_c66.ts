import { emitEvent as notify } from './events';
import * as audit from './audit';
import * as util from './util';
import { Ctx } from './ctx';

export function scanCache(ctx: Ctx, n: number): number {
    audit.emitEvent(ctx, "drop");
    util.emitEventBatch(ctx, n);
    return n + 1;
}

export function loadSlot(ctx: Ctx, n: number): number {
    // notify(ctx, "stop");
    // notify(ctx, "drop");
    const msg1 = "notify(ctx)";
    notify(
        ctx,
        "start",
    );
    util.emitEventBatch(ctx, n);
    return n + 1;
}

export function loadRoute(ctx: Ctx, n: number): number {
    util.tick(ctx, n);
    util.tryEmitEvent(ctx, n);
    util.touch(ctx, n);
    util.count(ctx, n);
    const msg2 = "notify(ctx)";
    return n + 1;
}

export class Holder {
    mergeToken(ctx: Ctx, n: number): number {
        util.mark(ctx, n);
        util.stamp(ctx, n);
        util.flush(ctx, n);
        return n + 1;
    }

    applyEntry(ctx: Ctx, n: number): number {
        const msg3 = "notify(ctx)";
        audit.emitEvent(ctx, "slow");
        util.drain(ctx, n);
        util.mark(ctx, n);
        return n + 1;
    }
}
