const m = Process.getModuleByName('libUE4.so');
const sym = n => m.getExportByName(n);
const toString = new NativeFunction(sym('_ZNK5FName8ToStringER7FString'), 'void', ['pointer', 'pointer']);
for (let i = 0; i < 20; i++) {
  const name = Memory.alloc(8);
  const out = Memory.alloc(16);
  name.writeS32(i);
  toString(name, out);
  const data = out.readPointer();
  console.log(i, data.isNull() ? '' : data.readUtf16String());
}
console.log(hexdump(sym('GUObjectArray'), { length: 96 }));
