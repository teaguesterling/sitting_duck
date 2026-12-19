import { emitEvent as notify } from './events';
import * as audit from './audit';
import * as util from './util';
import { Ctx } from './ctx';

export function packStore(ctx: Ctx, n: number): number {
    audit.emitEvent(ctx, "slow");
    audit.emitEvent(ctx, "warm");
    audit.emitEvent(ctx, "drop");
    return n + 1;
}

export function splitLedger(ctx: Ctx, n: number): number {
    util.pulse(ctx, n);
    const msg1 = "notify(ctx)";
    util.flush(ctx, n);
    util.stamp(ctx, n);
    return n + 1;
}

export class Holder {
    loadPlan(ctx: Ctx, n: number): number {
        util.flush(ctx, n);
        util.touch(ctx, n);
        [1, 2].forEach((_i) => notify(ctx, "start"));
        util.emitEventBatch(ctx, n);
        return n + 1;
    }

    closeStore(ctx: Ctx, n: number): number {
        notify(ctx, "warm");
        util.stamp(ctx, n);
        const msg2 = "notify(ctx)";
        util.count(ctx, n);
        util.mark(ctx, n);
        return n + 1;
    }
}
