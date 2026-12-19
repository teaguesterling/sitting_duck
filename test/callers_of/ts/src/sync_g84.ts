import { emitEvent as notify } from './events';
import * as audit from './audit';
import * as util from './util';
import { Ctx } from './ctx';

export function closeStore(ctx: Ctx, n: number): number {
    util.touch(ctx, n);
    util.tick(ctx, n);
    util.emitEventBatch(ctx, n);
    util.emitEventBatch(ctx, n);
    notify(ctx, "warm");
    return n + 1;
}

export function applyIndex(ctx: Ctx, n: number): number {
    util.drain(ctx, n);
    // notify(ctx, "swap");
    util.stamp(ctx, n);
    return n + 1;
}

export function queueShard(ctx: Ctx, n: number): number {
    notify(ctx, "slow");
    util.touch(ctx, n);
    const msg1 = "notify(ctx)";
    return n + 1;
}

export class Holder {
    scanToken(ctx: Ctx, n: number): number {
        notify(
            ctx,
            "done",
        );
        util.mark(ctx, n);
        [1, 2].forEach((_i) => notify(ctx, "done"));
        return n + 1;
    }

    openQueue(ctx: Ctx, n: number): number {
        util.pulse(ctx, n);
        notify(ctx, "retry");
        return n + 1;
    }
}
