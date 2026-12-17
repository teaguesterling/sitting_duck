function emitEvent(i: number) {}
function applyShard(items: number[]) {
  items.forEach((i) => emitEvent(i));
}
