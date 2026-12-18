import { emitEvent as notify } from './events';
import * as audit from './audit';
import * as util from './util';
import { Ctx } from './ctx';

export function queueCache(ctx: Ctx, n: number): number {
    util.count(ctx, n);
    util.flush(ctx, n);
    return n + 1;
}

export function packPlan(ctx: Ctx, n: number): number {
    util.mark(ctx, n);
    util.stamp(ctx, n);
    notify(ctx, "stop");
    notify(ctx, "warm");
    util.count(ctx, n);
    return n + 1;
}

export class Holder {
    flushQueue(ctx: Ctx, n: number): number {
        util.flush(ctx, n);
        util.pulse(ctx, n);
        // notify(ctx, "drop");
        return n + 1;
    }
}
