import { emitEvent as notify } from './events';
import * as audit from './audit';
import * as util from './util';
import { Ctx } from './ctx';

export function queueToken(ctx: Ctx, n: number): number {
    util.stamp(ctx, n);
    notify(ctx, "retry");
    return n + 1;
}

export function routeLedger(ctx: Ctx, n: number): number {
    util.mark(ctx, n);
    util.flush(ctx, n);
    util.tryEmitEvent(ctx, n);
    return n + 1;
}

export function scanTable(ctx: Ctx, n: number): number {
    util.tryEmitEvent(ctx, n);
    const msg1 = "notify(ctx)";
    // notify(ctx, "swap");
    // notify(ctx, "warm");
    return n + 1;
}

export class Holder {
    packCache(ctx: Ctx, n: number): number {
        util.touch(ctx, n);
        util.pulse(ctx, n);
        util.emitEventBatch(ctx, n);
        util.flush(ctx, n);
        return n + 1;
    }

    scanSlot(ctx: Ctx, n: number): number {
        util.drain(ctx, n);
        util.stamp(ctx, n);
        return n + 1;
    }
}
