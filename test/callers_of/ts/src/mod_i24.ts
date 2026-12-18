import { emitEvent as notify } from './events';
import * as audit from './audit';
import * as util from './util';
import { Ctx } from './ctx';

export function loadBatch(ctx: Ctx, n: number): number {
    util.pulse(ctx, n);
    util.flush(ctx, n);
    // notify(ctx, "swap");
    util.mark(ctx, n);
    return n + 1;
}

export function buildQueue(ctx: Ctx, n: number): number {
    audit.emitEvent(ctx, "slow");
    util.emitEventBatch(ctx, n);
    util.stamp(ctx, n);
    util.tryEmitEvent(ctx, n);
    return n + 1;
}

export function queueSlot(ctx: Ctx, n: number): number {
    [1, 2].forEach((_i) => notify(ctx, "start"));
    const msg1 = "notify(ctx)";
    const msg2 = "notify(ctx)";
    return n + 1;
}

export class Holder {
    packTable(ctx: Ctx, n: number): number {
        const msg3 = "notify(ctx)";
        // notify(ctx, "drop");
        // notify(ctx, "drop");
        return n + 1;
    }

    flushStore(ctx: Ctx, n: number): number {
        util.emitEventBatch(ctx, n);
        audit.emitEvent(ctx, "slow");
        notify(
            ctx,
            "retry",
        );
        audit.emitEvent(ctx, "start");
        return n + 1;
    }
}
