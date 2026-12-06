# Milestones 1 to 10

Split out of [SCOPE.md](../../SCOPE.md) section 4, unchanged: the milestone numbers stay, as other documents
cite them.

## 4. Milestones

Each is proven on the user's console, as xost's milestones were.

1. **A `.xex` that runs from the dashboard.** Done when:
   - `elf2xex` turns a GCC ELF into a XEX2 with a valid PE image, imports, TLS and an entry point;
   - it launches from the dashboard, writes a log file to USB or HDD, and returns to the dashboard with
     `XamLoaderTerminateTitle`;
   - the notes record which XEX checks the console's kernel enforces (section 2.2).
2. **The runtime.** Done when a test title:
   - runs two threads that hand work over through events and a semaphore;
   - reads and writes files through newlib;
   - logs a controller's state from `XamInputGetState`;
   - plays a tone through the audio render-driver client.
3. **The C++23 runtime** (section 2.5). Done when a test title built with `-std=c++23`, logging each result:
   - runs static constructors before `main`, and allocates aligned and over-aligned objects;
   - runs `std::jthread`s that share a `std::mutex` and a `std::condition_variable`, and reads `thread_local` values
     that differ per thread;
   - counts with `std::atomic` (32- and 64-bit), and wakes a thread through `std::atomic::wait`/`notify_one`, with the
     waiting thread measured to sleep rather than spin;
   - throws and catches an exception, including one thrown on another thread and passed back through
     `std::exception_ptr`, and uses `dynamic_cast`;
   - times a known delay with `std::chrono::steady_clock`, and prints the date from `system_clock`;
   - lists, creates and removes a directory with `std::filesystem`;
   - writes its results with `std::println`, and uses `std::expected` and `std::format`.

   `std::stacktrace` with names is a later item (section 2.5).
4. **The command processor.** Done when:
   - the title allocates write-combined physical memory and initialises the ring and the read-pointer write-back;
   - it submits `NOP` and an `EVENT_WRITE` fence and sees the fence value land in memory;
   - the microcode question (section 3.2) is answered.
5. **A cleared screen.** Done when the title clears an eDRAM colour target, resolves it to a front buffer in memory,
   and presents it through the display controller, every frame, in a colour that changes over time. The kernel's
   `VdSwap` doesn't flip on the user's console (docs/HARDWARE.md). The front buffer was 640x480, the kernel's mode
   scaled to the output; 1280x720 came with item 10.
6. **A triangle.** Done when a xost vertex and pixel shader, loaded by the SDK's own loader with `IM_LOAD`, draw a
   coloured triangle from a vertex buffer, with the vertex format set by fetch constants.
7. **A textured quad.** Done when a texture uploaded by the SDK samples correctly: linear first, then tiled through the
   SDK's `Tiled2D`.
8. **Render to texture.** Done when a scene resolves to a texture that a second pass samples. A translation layer
   relies on exactly this.
9. **Frame pacing.** Done when frames are paced to vsync through the interrupt callback and fences, with two frames in
   flight and no stalls or tearing over a 10-minute run.
10. **720p**, agreed after milestone 9. Done when titles get a 1280x720 front buffer by default, which the display's
    scaler fits to the console's output (1:1 at 720p, 1.5x at 1080), and can still ask for the kernel's 640x480; the
    GPU tests pass at 1280x720 on hardware, a capture shows the scaled test image whole, and the console goes back to
    Aurora. Interlaced outputs keep the kernel's mode until scaling there is tried.

After milestone 9, the SDK and the GPU layer are a complete base. A later translation layer can build on them: render
passes on eDRAM and resolves, descriptors on fetch and shader constants, and shaders from xost's GLSL path. That layer
is vulkan4xenon, scoped in its own repository's docs/ROADMAP.md (Z:\vulkan4xenon).
