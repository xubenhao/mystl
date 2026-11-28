# mystl 使用指导

> 本文件面向"在新项目中使用 mystl"的场景。读完本文件即可正确地引入、编译、选型并使用各组件，避免已知的坑。

## 1. 项目概况

- **名称/命名空间**：`mystl`（`namespace mystl`），个人实现的 C++ 泛型容器库，面向低延迟场景。
- **形态**：纯头文件库（header-only），C++17，无第三方依赖，仅依赖编译器内建。
- **源码布局**（以仓库根为 `MYSTL_ROOT`）：
  ```
  include/mystl/
    mystl.hpp                  # 总入口：包含下面全部模块
    core/                      # type_traits / allocator / 迭代器 / pair / hash / algorithm / uninitialized / utility / functional
    containers/                # array, vector, list, deque, hashmap, multihashmap, queue, stack, priority_queue
    containers/detail/         # hashtable（哈希容器共用实现，一般不直接包含）
    memory/                    # fixed_size_allocator
    concurrent/                # spsc_queue, mpsc_queue
  ```
- 所有容器支持可插拔分配器（含自定义 rebind），迭代器行为与 STL 一致。

## 2. 集成方式（三选一）

### 方式 A：CMake `add_subdirectory`（推荐，源码随项目走）

```cmake
set(MYSTL_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(MYSTL_BUILD_BENCH OFF CACHE BOOL "" FORCE)
add_subdirectory(third_party/mystl)      # MYSTL_ROOT 拷到 third_party/mystl
target_link_libraries(your_target PRIVATE mystl::mystl Threads::Threads)
find_package(Threads REQUIRED)
```

### 方式 B：`find_package`（mystl 已安装到某 prefix）

```bash
cmake --install <mystl_build_dir> --prefix /your/prefix
```
```cmake
list(APPEND CMAKE_PREFIX_PATH /your/prefix)
find_package(mystl REQUIRED)
target_link_libraries(your_target PRIVATE mystl::mystl Threads::Threads)
```

### 方式 C：直接加 include 路径（无 CMake 时）

```bash
g++ -std=c++17 -O3 -I/path/to/mystl/include main.cpp -pthread
```

编译选项建议：Release 下 `-O3`（低延迟代码路径对优化敏感）；开发/验证阶段可开 `-fsanitize=address,undefined`，并发代码用 `-fsanitize=thread`（无锁队列已用 TSan 验证过，新写的并发调用方仍建议过一遍 TSan）。

## 3. 头文件包含

```cpp
#include <mystl/mystl.hpp>      // 总入口，一次引入全部模块
// 或按需包含，例如：
#include <mystl/containers/vector.hpp>
#include <mystl/concurrent/spsc_queue.hpp>
```

注意：core 里的 `algorithm`、`functional`、`pair`、`type_traits`、`utility` 等在 `mystl` 命名空间内，与 `std` 同名设施不冲突。项目代码可同时使用 `std::` 和 `mystl::`。

## 4. 组件速查

### 4.1 顺序容器（接口与 STL 核心子集一致）

```cpp
mystl::array<T, N>
mystl::vector<T, Alloc = mystl::allocator<T>>
mystl::list<T, Alloc>
mystl::deque<T, Alloc>          // 中控 map + 离散缓冲区实现
```

用法与 `std` 对应容器基本一致：`push_back/emplace_back`、`insert/emplace(pos, args...)`、迭代器遍历、`size()/empty()/clear()` 等。

### 4.2 容器适配器

```cpp
mystl::stack<T, Container = mystl::deque<T>>
mystl::queue<T, Container = mystl::deque<T>>
mystl::priority_queue<T, Container = mystl::vector<T>, Compare = mystl::less<T>>
```

### 4.3 哈希容器（SGI/libstdc++ 风格单链表哈希表）

```cpp
mystl::hashmap<Key, T, Hash = mystl::hash<Key>, KeyEqual = mystl::equal_to<Key>, Alloc = mystl::allocator<pair<const Key, T>>>
mystl::hashset<Key, Hash, KeyEqual, Alloc>
mystl::multihashmap<Key, T, ...>   // 相同键的元素在链表上连续
mystl::multihashset<Key, ...>
```

已知取舍：迭代器为**前向迭代器**（单链表结构决定），无反向迭代、无 `operator--`。

### 4.4 内存分配器（低延迟核心，见第 5 节规则）

```cpp
mystl::allocator<T>                  // 默认，直通 ::operator new/delete
mystl::fixed_size_allocator<T>       // 固定尺寸自由链表池，热路径零分支
```

### 4.5 无锁队列（见第 6 节线程角色约束）

```cpp
mystl::spsc_queue<T, Alloc = mystl::allocator<T>> q(capacity);   // 容量向上取整到 2 的幂
mystl::mpsc_queue<T, Alloc> q;                                   // 链式，无界
```

## 5. 分配器使用规则（重点，违反会出隐蔽 bug）

### 5.1 `fixed_size_allocator<T>`

- **复制构造共享池**（refcount），**rebind 构造独立成池**。
- **线程亲和**：refcount 非原子，同一池只能由单线程使用。多线程场景每个线程持有自己的分配器实例（各自成池）。
- 启动期可预热：`fixed_size_allocator<T> alloc(1024);`（预分配 1024 个块）。
- **对齐 alignof 驱动**：`alignas(64)` 的类型自然获得 64 对齐（缓存行对齐对象走 C++17 对齐 new），上限 128 为防滥用护栏；`n > 1` 的连续数组回退路径同样满足 `alignof(T)`。
- **主动收缩 `shrink()`**：释放所有"完全空闲"的块（含存活 slot 的块一律保留），返回释放块数。典型时机：收盘后/低峰期；必须与池属线程串行，期间不得有并发 allocate/deallocate；**不要**在分配热路径上调用。


### 5.3 选型建议

| 场景 | 推荐 |
|---|---|
| 普通业务路径 | 默认 `mystl::allocator<T>` 或直接用 `std` 容器 |
| 单线程热路径、元素类型固定且尺寸小（如订单/报单对象） | `fixed_size_allocator<T>`，每线程一池 + 启动预热 |
| 与 `std` 容器混用 | 本库分配器同样适配 `std::list<T, mystl::fixed_size_allocator<T>>` 等 |

## 6. 无锁队列线程角色约束

### 6.1 `spsc_queue<T>`（单生产者单消费者）

- **严格角色划分**：`try_push/try_emplace` 仅生产者线程调用；`try_pop` 仅消费者线程调用。两侧方法绝不可跨线程混调，也不允许两个生产者或两个消费者。
- 满时 `try_push` 返回 `false`（不阻塞、不扩容）；空时 `try_pop` 返回 `false`。
- `size()` 是近似值（无锁语义下无法取得精确瞬时值）。
- 析构时双方必须已停止并发访问（析构函数不做同步，直接销毁未消费元素）。

### 6.2 `mpsc_queue<T>`（多生产者单消费者）

- `push/emplace`：**任意多线程并发**调用。
- `try_pop`：**仅一个消费者线程**调用。
- **`try_pop` 返回 `false` 有两种含义**：队列空，或某生产者正处于"exchange 与补链之间"的中间态（暂时性失败）。调用方应稍后重试，不能把单次 `false` 当作"队列已空、可以退出"的判据；判退出需结合业务关停信号。

```cpp
// 典型用法：行情线程 -> 策略线程
mystl::spsc_queue<Tick> md_queue(4096);   // 容量取 2 的幂附近即可
// 生产者线程：
while (md_queue.try_emplace(tick)) {}
// 消费者线程：
Tick t;
while (md_queue.try_pop(t)) { handle(t); }
```

MPSC 节点内存走可插拔分配器，配合 `mystl::fixed_size_allocator` 吞吐约翻倍。

## 7. 与 std 的差异与已知取舍（使用前请知悉）

1. **哈希容器迭代器仅前向**；multi 系列保证 `equal_range` 元素在链上连续。
2. **异常安全前提**：与 std 相同，涉及"先转移、后提交"的插入操作（如 vector 扩容转移、rehash）保持强异常保证依赖元素的移动/拷贝构造不抛异常（内部经 `is_nothrow` 选择转移方式）；目标位置插入类操作保持容器一致性同样隐含"元素构造不抛异常"这一前提。若元素类型构造可能抛异常，热路径外请优先 `std` 容器或确保异常只发生在无外部可见副作用的阶段。
3. `deque::shrink_to_fit()` 为兼容接口的空实现。
4. 无锁队列 `size()/empty()` 均为近似判定。
5. `fixed_size_allocator` 池非线程安全（每线程一池）。
6. 接口是 STL 核心子集：未实现的边角接口（完整 allocator 协议的全部成员、所有 `emplace_hint` 重载等）不要假设存在，用到时先查头文件确认。

## 8. 最小完整示例

```cpp
// main.cpp
#include <mystl/mystl.hpp>
#include <string>
#include <cstdio>

struct Order { int id; double px; int qty; };

int main() {

    mystl::vector<int, mystl::fixed_size_allocator<int>> v;
    for (int i = 0; i < 100; ++i) v.push_back(i);

    mystl::hashmap<std::string, int> m;
    m["au2606"] = 6;

    mystl::list<Order, mystl::fixed_size_allocator<Order>> orders;
    orders.push_back(Order{1, 612.5, 2});

    mystl::spsc_queue<Order> q(1024);
    q.try_push(Order{2, 613.0, 1});
    Order out;
    if (q.try_pop(out)) std::printf("pop %d\n", out.id);
}
```

## 9. 自检清单（在新项目接入后跑一遍）

- 编译通过且无 `-Wall -Wextra` 新增告警；
- `fixed_size_allocator` 的每个池仅被一个线程使用（review 分配器实例的流向）；
- 涉及跨容器节点转移的代码（splice/merge/sort 辅助结构）确认共享同一节点池；
- 无锁队列两侧线程角色单一，消费者处理 `try_pop == false` 的暂时性失败语义；
- 并发路径过一遍 TSan，整体过一遍 ASan/UBSan。
