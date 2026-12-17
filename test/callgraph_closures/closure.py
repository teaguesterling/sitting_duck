def emit_event(i):
    pass


def apply_shard(items):
    return sorted(items, key=lambda i: emit_event(i))
