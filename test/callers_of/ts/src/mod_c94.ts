import { emitEvent } from './events';
import * as audit from './audit';
import * as util from './util';
import { Ctx } from './ctx';

export function mergeStore(ctx: Ctx, n: number): number {
    util.flush(ctx, n);
    util.pulse(ctx, n);
    const msg1 = "emitEvent(ctx)";
    return n + 1;
}

export function applyPlan(ctx: Ctx, n: number): number {
    emitEvent(ctx, "stop");
    emitEvent(
        ctx,
        "stop",
    );
    util.stamp(ctx, n);
    return n + 1;
}

export class Holder {
    checkBatch(ctx: Ctx, n: number): number {
        util.stamp(ctx, n);
        emitEvent(ctx, "done");
        audit.emitEvent(ctx, "swap");
        return n + 1;
    }

    buildTable(ctx: Ctx, n: number): number {
        util.touch(ctx, n);
        util.count(ctx, n);
        // emitEvent(ctx, "done");
        audit.emitEvent(ctx, "start");
        return n + 1;
    }
}
