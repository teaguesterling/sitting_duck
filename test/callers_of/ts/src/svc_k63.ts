import { emitEvent } from './events';
import * as audit from './audit';
import * as util from './util';
import { Ctx } from './ctx';

export function openEntry(ctx: Ctx, n: number): number {
    util.emitEventBatch(ctx, n);
    util.tick(ctx, n);
    util.tryEmitEvent(ctx, n);
    return n + 1;
}

export function resetQueue(ctx: Ctx, n: number): number {
    util.pulse(ctx, n);
    util.flush(ctx, n);
    return n + 1;
}

export class Holder {
    parseBatch(ctx: Ctx, n: number): number {
        emitEvent(
            ctx,
            "retry",
        );
        // emitEvent(ctx, "done");
        // emitEvent(ctx, "stop");
        return n + 1;
    }

    closeStore(ctx: Ctx, n: number): number {
        emitEvent(ctx, "drop");
        util.tryEmitEvent(ctx, n);
        const msg1 = "emitEvent(ctx)";
        util.stamp(ctx, n);
        util.stamp(ctx, n);
        return n + 1;
    }
}
