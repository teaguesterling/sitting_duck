// #250: ordinary dart calls. The callee and its argument_part are siblings,
// so a call is the `selector` that holds the arguments.
int add(int a, int b) => a + b;

void main() {
  var x = add(1, 2);
  print(x);
  obj.method(3);
  a.b.c(4);
  obj?.m(6);
}
