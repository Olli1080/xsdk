GXX=/root/xsdk-gcc/bin/powerpc-xsdk-elf-g++
W=/root/m79/lnk2x; mkdir -p $W
n=0; ok=0; bad=0
c() { # label, std, includes, body
  n=$((n+1)); printf '%s\nvoid f() {\n%s\n}\nint main() { f(); return 0; }\n' "$3" "$4" > $W/t$n.cc
  if ! $GXX -mcpu=cell -fno-pic -std=$2 -O2 -I/root/m79x/include -c $W/t$n.cc -o $W/t$n.o 2>$W/t$n.err; then
    printf 'skip  %-5s %s   (does not compile)\n' "$2" "$1"; return; fi
  if $GXX -static -nostdlib -T /root/m79x/src/xsdk.ld $W/t$n.o -Wl,--start-group -lstdc++ /root/m79x/build/libxsdk.a -lc -lm -lgcc -Wl,--end-group -o $W/t$n.elf 2>$W/t$n.lerr
  then ok=$((ok+1)); printf 'links %-5s %s\n' "$2" "$1"
  else bad=$((bad+1)); printf 'UNDEF %-5s %s   -- %s\n' "$2" "$1" "$(grep -o -E "undefined reference to .[A-Za-z0-9_:~<>, ]+'?" $W/t$n.lerr | sort -u | head -4 | tr '\n' ';' | cut -c1-200)"; fi
}
S17=c++17; S20=c++20; S23=c++23
echo "## C++17"
c "filesystem: space"                $S17 '#include <filesystem>' 'std::error_code e; (void)std::filesystem::space("x", e);'
c "filesystem: canonical"            $S17 '#include <filesystem>' 'std::error_code e; (void)std::filesystem::canonical("x", e);'
c "filesystem: copy_file"            $S17 '#include <filesystem>' 'std::error_code e; std::filesystem::copy_file("a","b",e);'
c "filesystem: resize_file"          $S17 '#include <filesystem>' 'std::error_code e; std::filesystem::resize_file("a",1,e);'
c "filesystem: last_write_time set"  $S17 '#include <filesystem>' 'std::error_code e; std::filesystem::last_write_time("a", std::filesystem::file_time_type::clock::now(), e);'
c "filesystem: create_symlink"       $S17 '#include <filesystem>' 'std::error_code e; std::filesystem::create_symlink("a","b",e);'
c "filesystem: hard_link_count"      $S17 '#include <filesystem>' 'std::error_code e; (void)std::filesystem::hard_link_count("a",e);'
c "filesystem: temp_directory_path"  $S17 '#include <filesystem>' 'std::error_code e; (void)std::filesystem::temp_directory_path(e);'
c "filesystem: permissions"          $S17 '#include <filesystem>' 'std::error_code e; std::filesystem::permissions("a", std::filesystem::perms::owner_read, e);'
c "filesystem: recursive_directory_iterator" $S17 '#include <filesystem>' 'for (auto &d : std::filesystem::recursive_directory_iterator(".")) (void)d;'
c "memory_resource: synchronized_pool" $S17 '#include <memory_resource>' 'std::pmr::synchronized_pool_resource r; (void)r.allocate(8);'
c "memory_resource: monotonic_buffer"  $S17 '#include <memory_resource>' 'char b[64]; std::pmr::monotonic_buffer_resource r(b, 64); (void)r.allocate(8);'
c "shared_mutex"                     $S17 '#include <shared_mutex>' 'std::shared_mutex m; std::shared_lock l(m);'
c "shared_timed_mutex"               $S17 '#include <shared_mutex>
#include <chrono>' 'std::shared_timed_mutex m; (void)m.try_lock_for(std::chrono::milliseconds(1));'
c "timed_mutex"                      $S17 '#include <mutex>
#include <chrono>' 'std::timed_mutex m; (void)m.try_lock_for(std::chrono::milliseconds(1));'
c "recursive_timed_mutex"            $S17 '#include <mutex>
#include <chrono>' 'std::recursive_timed_mutex m; (void)m.try_lock_for(std::chrono::milliseconds(1));'
c "scoped_lock"                      $S17 '#include <mutex>' 'std::mutex a,b; std::scoped_lock l(a,b);'
c "std::async"                       $S17 '#include <future>' 'auto r = std::async(std::launch::async, []{ return 1; }); (void)r.get();'
c "charconv: to_chars(double)"       $S17 '#include <charconv>' 'char b[32]; (void)std::to_chars(b, b+32, 1.5);'
c "charconv: from_chars(double)"     $S17 '#include <charconv>' 'double d; const char s[]="1.5"; (void)std::from_chars(s, s+3, d);'
c "charconv: from_chars(long double)" $S17 '#include <charconv>' 'long double d; const char s[]="1.5"; (void)std::from_chars(s, s+3, d);'
c "random_device"                    $S17 '#include <random>' 'std::random_device r; (void)r();'
c "hardware_destructive_interference_size" $S17 '#include <new>' '(void)std::hardware_destructive_interference_size;'
c "uncaught_exceptions"              $S17 '#include <exception>' '(void)std::uncaught_exceptions();'
c "special maths: riemann_zeta"      $S17 '#include <cmath>' '(void)std::riemann_zeta(2.0);'
c "special maths: beta"              $S17 '#include <cmath>' '(void)std::beta(1.0, 2.0);'
c "execution policies"               $S17 '#include <algorithm>
#include <execution>
#include <vector>' 'std::vector<int> v(10); std::sort(std::execution::par, v.begin(), v.end());'
c "std::any, optional, variant"      $S17 '#include <any>
#include <optional>
#include <variant>' 'std::any a = 1; std::optional<int> o = 2; std::variant<int, float> v = 3;'
c "std::aligned_alloc"               $S17 '#include <cstdlib>' '(void)std::aligned_alloc(16, 16);'
c "std::quick_exit"                  $S17 '#include <cstdlib>' 'std::quick_exit(0);'
c "std::at_quick_exit"               $S17 '#include <cstdlib>' '(void)std::at_quick_exit(nullptr);'
c "std::timespec_get"                $S17 '#include <ctime>' 'std::timespec t; (void)std::timespec_get(&t, 1);'
c "<cuchar>: mbrtoc16"               $S17 '#include <cuchar>' 'std::mbstate_t s{}; char16_t c; (void)std::mbrtoc16(&c, "a", 1, &s);'
c "std::byte, string_view, clamp, gcd, sample" $S17 '#include <cstddef>
#include <string_view>
#include <algorithm>
#include <numeric>
#include <iterator>' 'std::byte b{1}; std::string_view sv="a"; (void)std::clamp(1,0,2); (void)std::gcd(4,6);'
echo "## C++20"
c "barrier"                          $S20 '#include <barrier>' 'std::barrier b(1); b.arrive_and_wait();'
c "latch"                            $S20 '#include <latch>' 'std::latch l(1); l.count_down();'
c "counting_semaphore"               $S20 '#include <semaphore>
#include <chrono>' 'std::counting_semaphore<4> s(1); (void)s.try_acquire_for(std::chrono::milliseconds(1));'
c "osyncstream"                      $S20 '#include <syncstream>
#include <iostream>' 'std::osyncstream(std::cout) << 1;'
c "atomic wait/notify"               $S20 '#include <atomic>' 'std::atomic<int> a{0}; a.wait(1); a.notify_one();'
c "atomic_ref"                       $S20 '#include <atomic>' 'int i=0; std::atomic_ref<int> r(i); r++;'
c "atomic<shared_ptr>"               $S20 '#include <atomic>
#include <memory>' 'std::atomic<std::shared_ptr<int>> a; (void)a.load();'
c "jthread + stop_token"             $S20 '#include <thread>
#include <stop_token>' 'std::jthread t([](std::stop_token){});'
c "chrono: current_zone"             $S20 '#include <chrono>' '(void)std::chrono::current_zone();'
c "chrono: locate_zone, zoned_time"  $S20 '#include <chrono>' 'std::chrono::zoned_time z("Europe/Berlin", std::chrono::system_clock::now()); (void)z;'
c "chrono: utc_clock"                $S20 '#include <chrono>' '(void)std::chrono::utc_clock::now();'
c "chrono: tai_clock, gps_clock"     $S20 '#include <chrono>' '(void)std::chrono::tai_clock::now(); (void)std::chrono::gps_clock::now();'
c "chrono: file_clock"               $S20 '#include <chrono>' '(void)std::chrono::file_clock::now();'
c "chrono: year_month_day"           $S20 '#include <chrono>' 'std::chrono::year_month_day d{std::chrono::year(2026)/12/6}; (void)d;'
c "chrono: get_tzdb().leap_seconds"  $S20 '#include <chrono>' '(void)std::chrono::get_tzdb().leap_seconds.size();'
c "format"                           $S20 '#include <format>' '(void)std::format("{} {:>5}", 1, "a");'
c "source_location"                  $S20 '#include <source_location>' '(void)std::source_location::current();'
c "span, bit, numbers, ranges, concepts" $S20 '#include <span>
#include <bit>
#include <numbers>
#include <ranges>
#include <concepts>
#include <vector>' 'std::vector<int> v{1,2,3}; std::span s(v); (void)std::popcount(7u); (void)std::numbers::pi; for (int x : v | std::views::filter([](int i){return i>1;})) (void)x;'
c "coroutine"                        $S20 '#include <coroutine>' 'std::suspend_always a; (void)a;'
echo "## C++23"
c "print to stdout and FILE*"        $S23 '#include <print>
#include <cstdio>' 'std::println("{}", 1); std::print(stderr, "{}", 2);'
c "stacktrace: current"              $S23 '#include <stacktrace>' 'auto t = std::stacktrace::current(); (void)t.size();'
c "stacktrace: description"          $S23 '#include <stacktrace>' 'auto t = std::stacktrace::current(); if (t.size()) (void)t[0].description();'
c "expected"                         $S23 '#include <expected>' 'std::expected<int, int> e = 1; (void)e.value();'
c "mdspan"                           $S23 '#include <mdspan>' 'int a[6]; std::mdspan m(a, 2, 3); (void)m[1, 2];'
c "flat_map, flat_set"               $S23 '#include <flat_map>
#include <flat_set>' 'std::flat_map<int,int> m; m[1]=2; std::flat_set<int> s; s.insert(1);'
c "generator"                        $S23 '#include <generator>' 'auto g = []() -> std::generator<int> { co_yield 1; }; (void)g;'
c "spanstream"                       $S23 '#include <spanstream>' 'char b[16]; std::ospanstream o(std::span<char>(b)); o << 1;'
c "stdfloat: float16_t"              $S23 '#include <stdfloat>' 'std::float16_t x = 1.0f16; (void)x;'
c "stdfloat: bfloat16_t"             $S23 '#include <stdfloat>' 'std::bfloat16_t x = 1.0bf16; (void)x;'
c "stdfloat: float32_t, float64_t"   $S23 '#include <stdfloat>' 'std::float32_t a = 1.0f32; std::float64_t b = 1.0f64; (void)a; (void)b;'
c "stdfloat: float128_t"             $S23 '#include <stdfloat>' 'std::float128_t x = 1.0f128; (void)x;'
c "move_only_function"               $S23 '#include <functional>' 'std::move_only_function<int()> f = []{ return 1; }; (void)f();'
c "out_ptr, inout_ptr"               $S23 '#include <memory>' 'std::unique_ptr<int> p; int *q = nullptr; (void)std::out_ptr(p); (void)q;'
c "byteswap, to_underlying, unreachable" $S23 '#include <bit>
#include <utility>' '(void)std::byteswap(1u); enum class E : int { a }; (void)std::to_underlying(E::a);'
c "ranges::to"                       $S23 '#include <ranges>
#include <vector>' 'auto v = std::views::iota(0, 3) | std::ranges::to<std::vector>(); (void)v;'
c "formatting ranges"                $S23 '#include <format>
#include <vector>' '(void)std::format("{}", std::vector<int>{1,2});'
c "print of std::chrono"             $S23 '#include <format>
#include <chrono>' '(void)std::format("{}", std::chrono::system_clock::now());'
echo
echo "total $n  ok $ok  FAIL $bad"
