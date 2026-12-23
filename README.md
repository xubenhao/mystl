# mystl — 面向低延迟场景的个人 STL

C++17 头文件库：自实现常用泛型容器、固定尺寸内存分配器、SPSC/MPSC 无锁队列，配套差分测试与基准。

## 功能总览

| 模块 | 内容 | 要点 |
|---|---|---|
| 核心设施 | type_traits / allocator_traits / 迭代器 / pair / 堆算法 / uninitialized 系列 | 自实现，仅依赖编译器内建 |
| 顺序容器 | array, vector, list, deque | 接口与 STL 核心子集一致，迭代器用法一致 |
| 容器适配器 | stack, queue, priority_queue | 默认底层 deque / vector，可替换 |
| 哈希容器 | hashmap, hashset, multihashmap, multihashset | SGI/libstdc++ 风格单链表哈希表 |
| 固定尺寸分配器 | `fixed_size_allocator<T>` | 单自由链表热路径零分支；alignof 驱动对齐（支持 `alignas(64)`）；显式 `shrink()` 离线收缩 |
| 无锁队列 | `spsc_queue<T>`, `mpsc_queue<T>` | 环形缓冲 / Vyukov 链式，TSan 验证 |

所有容器支持可插拔分配器（含自定义 rebind），迭代器行为与 STL 一致。

## 构建与测试

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/tests/mystl_tests        # 49 个用例 / 约 59.5 万项断言
./build/bench/bench_containers   # 容器 vs libstdc++
./build/bench/bench_hash_alloc   # 哈希容器 + 固定尺寸池
./build/bench/bench_lockfree     # 无锁队列 vs 互斥锁队列
```

安装（头文件 + CMake 包配置）：

```bash
cmake --install build --prefix /your/prefix
# 消费端：find_package(mystl) 后链接 mystl::mystl
```

## 使用示例

```cpp
#include <mystl/mystl.hpp>

// 容器 + 分配器组合是基本用法
mystl::vector<int> v;
mystl::hashmap<std::string, int> m;
mystl::list<Order, mystl::fixed_size_allocator<Order>> orders;

// 固定池启动期预热（可选，构造时预建若干块，热线程零堆操作）
mystl::fixed_size_allocator<Order> alloc(1024);
mystl::list<Order, decltype(alloc)> hot_orders(alloc);

// 峰值过后（如收盘后）显式收缩空闲块，须与池属线程串行
// alloc.shrink();

// 无锁队列
mystl::spsc_queue<Tick> md_queue(1024);   // 行情线程 -> 策略线程
mystl::mpsc_queue<Signal> sig_queue;      // 多策略线程 -> 订单线程
```

## 关键设计决策

### 核心设施

- **type_traits 驱动一切编译期分支**：uninitialized 系列经 `is_trivially_copyable` 在 `memmove` 批量转移与逐个构造+异常回滚之间选择；vector 扩容转移经 `is_nothrow_move_constructible` 在移动与拷贝之间选择——热路径不为罕见类型付出成本；
- **allocator_traits 协议**：容器只依赖萃取后的五个操作（allocate/deallocate/construct/destroy/rebind），与具体分配器完全解耦——`fixed_size_allocator` 能注入任何容器、容器也能换任何分配器，靠的是这一层而不是硬编码；
- **迭代器 tag 体系**：算法按 `iterator_category` 编译期派发，list 的双向迭代器不会被喂给需要随机访问的算法；
- **uninitialized 系列**：所有容器构造/转移/销毁的公共底座，异常安全统一在这里收口（构造中途抛异常时回滚已构造前缀并移交所有权）。

### 顺序容器

- **array**：定长聚合的零开销包装，全部决策在编译期，无堆交互；
- **vector**：倍增扩容；扩容转移元素时按 `is_nothrow_move_constructible` 选择移动/拷贝，保证强异常安全；预留容量后 push_back 热路径与 libstdc++ 同档（基准见下）；
- **list**：哨兵节点双向循环链表。`splice`/`merge`/`sort` 全部是纯指针重链——**排序过程零节点分配、零节点释放、零值搬移**，节点内存自始至终原地不动。sort 为递归归并（split 两半各自排序再 merge），辅助链表经 `node_alloc_tag` 与主链表共享节点分配器；
- **deque**：中控 map + 离散缓冲区。迭代器持有四指针（cur/first/last/node），跨缓冲区步进为 O(1) 指针切换；两端插入删除不动既有元素，扫描访问缓存局部性优于链式结构。

### 容器适配器

stack / queue / priority_queue 不拥有任何存储逻辑：默认底层分别为 deque / deque / vector，比较器与容器均可替换，全部操作转发给底层——适配器的全部价值就是这层类型约束，不重复造轮子。

### 哈希容器（containers/detail/hashtable.hpp）

- 全部节点串在一条全局单链表上，`buckets_[i]` 存桶首节点的**前驱**指针：桶首插入、删除、rehash 全是 O(1) 指针操作，迭代 O(1) 步进，代价是放弃桶间有序（无此需求）；
- **hash code 条件缓存**（libstdc++ `_Cache_hash_code` 同策略）：整型/指针键配快速哈希不缓存（节点省 8B），字符串等慢哈希缓存；
- **扩容阈值预计算**（`_M_next_resize` 同款）：插入热路径一次整数比较，不做浮点除法；
- multi 插入挂到等价区间末尾，保证 `equal_range` 元素在链上连续。

### 无锁队列（concurrent/）

- **SPSC**：单调递增索引 + 掩码定位的环形缓冲，容量全部用满；head/tail 各占一条缓存行；**影子索引**（Vyukov 优化）——各方缓存对方索引快照，仅快照显示满/空才真正读对方的原子变量，把跨核缓存行传输降到批量级；release/acquire 严格配对：每操作恰好一次 acquire，且固定落在"读对方发布的索引"上（读自己的索引用 relaxed），快路径连这次 acquire 都可省（快照够用）；
- **MPSC**：Vyukov 链式——生产者一次 `exchange` 定序 + release 补链，消费者独占 tail，遇"已交换未补链"中间态返回暂时性失败；节点内存走可插拔分配器。

### 固定尺寸分配器（memory/fixed_size_allocator.hpp）

- **热路径一次指针弹出/压入**，严格 O(1)，无系统调用、无锁、无元数据（空闲 slot 内嵌 next 指针）；
- **线程亲和**（refcount 非原子）：一个线程一个池，这是"热路径零同步"的根基；
- **复制构造共享池、rebind 构造独立成池**——`list::sort` 的归并辅助结构曾因 rebind 新建独立池导致节点跨池重链后析构 UAF，为此引入 `node_alloc_tag` 内部构造（共享主链表节点池），库内所有临时结构一律遵守；
- **alignof 驱动对齐**：`alignas(64)` 的缓存行对齐对象天然受支持（上限 128 为防滥用护栏），块分配走 C++17 对齐 new 并严格配对删除；`n > 1` 的连续数组回退路径同样满足 `alignof(T)`；
- **显式 `shrink()`（非热路径）**：释放所有完全空闲的块，供峰值过后（如收盘后）做 RSS 回落；判定块归属的簿记只在收缩时重建（四遍：排序块基址 → 统计空闲 → 重建 free_list → 摘除释放），热路径零成本；
- 大块预切（约 4KB/块）摊薄分配成本、同块 slot 地址连续缓存友好；LIFO 复用保证刚释放的 slot 最热。

## 基准快照

测试机：ThinkPad T14s Gen 2i（笔记本环境，单次运行；比值 < 1 表示 mystl 更快）

容器 vs libstdc++：

| 项目 | mystl | std | 比值 |
|---|---|---|---|
| vector push_back 5M（增长） | 19.03 ms | 18.55 ms | x1.03 |
| vector push_back 5M（预留） | 3.76 ms | 3.89 ms | x0.97 |
| vector 随机访问 1M | 5.36 ms | 5.80 ms | x0.92 |
| deque 两端操作 2M×2 + 扫描 | 7.87 ms | 8.23 ms | x0.96 |
| list push_back 1M + sort | 300.78 ms | 611.94 ms | **x0.49（约 2 倍）** |
| priority_queue push/pop 1M | 83.35 ms | 97.04 ms | x0.86 |
| queue push/pop 3M | 4.52 ms | 5.07 ms | x0.89 |

哈希容器 + 固定尺寸池：

| 项目 | mystl/池 | 对照 | 比值 |
|---|---|---|---|
| hashmap\<int,int\> insert/find/erase 1M | 381.59 ms | 296.65 ms | x1.29 |
| hashmap\<string,int\> insert/find 500K | 256.06 ms | 194.87 ms | x1.31 |
| 裸 churn 5M（池 vs `operator new`） | 37.14 ms | 65.42 ms | x0.57 |
| list push/pop 500K（池 \| 默认分配器） | 3.67 ms | 6.21 ms | x0.59 |
| list push/pop 500K（`std::list` 参考） | — | 6.69 ms | 池比它快约 1.8 倍 |
| hashmap insert/erase 1M（池 \| 默认） | 159.12 ms | 351.21 ms | **x0.45（约 2.2 倍）** |

无锁队列（2M ops）：

| 项目 | 无锁 | 互斥锁队列 | 比值 |
|---|---|---|---|
| SPSC 1P1C | 3.58 ms（558.8 Mops/s） | 191.06 ms | **x0.02（约 53 倍）** |
| MPSC 2P1C | 93.53 ms（21.4 Mops/s） | 156.05 ms | x0.60 |

读数注意：绝对值受测试机负载影响漂移，比值跨环境更稳定；哈希容器慢于 libstdc++ 的差价主要是其缓存哈希码与更精细的桶管理，换来的是节点更小、结构更简单。

## 测试与验证

- 49 个用例 ：容器与 std 对应物做**随机操作序列差分对拍**（同操作序列、逐步比对可观察行为）；
- 分配器注入用 CountingAlloc 做**申请/归还配对记账**（抓泄漏与双重释放两个方向）；
- ASan + UBSan 全量干净；无锁队列经 **TSan** 验证无数据竞争；
- 并发完整性：SPSC 严格保序 200 万元素；MPSC 4 生产者 100 万元素无丢失、无重复、单生产者内保序。

## 已知取舍

- 哈希表迭代器为前向迭代器（单链表结构决定）；
- 固定池线程亲和（refcount 非原子），多线程每线程一池；小对象池化内存默认不归还 OS，`shrink()` 为显式离线收缩；
- `deque::shrink_to_fit()` 为兼容接口的空实现；
- MPSC `try_pop` 的 false 含"暂时性失败"语义，调用方需重试；
- 接口是 STL 核心子集，未覆盖全部边角重载（用到先查头文件）；
- 通用内存分配需求直接使用 std / glibc malloc，本库不内置。
