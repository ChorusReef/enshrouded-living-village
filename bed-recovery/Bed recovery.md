# Building resident bed recovery

Use the Windows x64 Zig C compiler. From this source directory run:

    zig cc -std=c11 -Wall -Wextra -Werror -O2 -shared -s -Iruntime/native/vendor -Iruntime resident_rally.c runtime/world_binding.c runtime/target_model.c -lshell32 -lole32 -luuid -o resident_rally.dll

For the lifecycle checks, replace resident_rally.c with test_lifecycle.c, omit -shared, and use test_lifecycle.exe as the output. Run the executable with assertions enabled.
