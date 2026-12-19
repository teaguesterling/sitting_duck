import { emitEvent } from './events';
import * as audit from './audit';
import * as util from './util';
import { Ctx } from './ctx';

export function closeToken(ctx: Ctx, n: number): number {
    util.emitEventBatch(ctx, n);
    util.count(ctx, n);
    emitEvent(
        ctx,
        "drop",
    );
    util.flush(ctx, n);
    return n + 1;
}

export function loadPlan(ctx: Ctx, n: number): number {
    emitEvent(ctx, "retry");
    util.count(ctx, n);
    emitEvent(ctx, "drop");
    return n + 1;
}

export class Holder {
    applyCache(ctx: Ctx, n: number): number {
        emitEvent(ctx, "warm");
        util.pulse(ctx, n);
        // emitEvent(ctx, "drop");
        return n + 1;
    }

    syncTable(ctx: Ctx, n: number): number {
        const msg1 = "emitEvent(ctx)";
        util.stamp(ctx, n);
        const msg2 = "emitEvent(ctx)";
        return n + 1;
    }
}
