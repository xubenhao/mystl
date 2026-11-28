# mystl — 面向低延迟场景的个人 STL

C++17 头文件库：自实现常用泛型容器、固定尺寸内存分配器、SPSC/MPSC 无锁队列，
配套差分测试与基准。

## 功能总览

| 模块 | 内容 | 要点 |
|---|---|---|
| 核心设施 | type_traits / allocator_traits / 迭代器 / pair / 堆算法 / uninitialized 系列 | 自实现，仅依赖编译器内建 |
| 顺序容器 | array, vector, list, deque | 接口与 STL 核心子集一致，迭代器用法一致 |
| 容器适配器 | stack, queue, priority_queue | 默认底层 deque / vector，可替换 |
| 哈希容器 | hashmap, hashset, multihashmap, multihashset | SGI/libstdc++ 风格单链表哈希表 |
| 固定尺寸分配器 | `fixed_size_allocator<T>` | 单自由链表，热路径零分支；alignof 驱动对齐（支持 `alignas(64)` 缓存行对齐对象，上限 128）；显式 `shrink()` 离线释放完全空闲的块 |
| 无锁队列 | `spsc_queue<T>`, `mpsc_queue<T>` | 环形缓冲 / 链式，TSan 验证 |

所有容器支持可插拔分配器（含自定义 rebind），迭代器行为与 STL 一致。

## 构建与测试

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/tests/mystl_tests        # 49 个用例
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
mystl::hashmap<std::string, int> m;
mystl::list<Order, mystl::fixed_size_allocator<Order>> orders;

// 无锁队列
mystl::spsc_queue<Tick> md_queue(1024);   // 行情线程 -> 策略线程
mystl::mpsc_queue<Signal> sig_queue;      // 多策略线程 -> 订单线程
```

## 关键设计决策

### 哈希表（containers/detail/hashtable.hpp）
- 全部节点串在一条全局单链表上，`buckets_[i]` 存桶首节点的**前驱**指针：
  桶首插入、删除、rehash 全是 O(1) 指针操作，迭代 O(1) 步进；
- **hash code 条件缓存**（libstdc++ `_Cache_hash_code` 同策略）：整型/指针键
  配快速哈希不缓存（节点省 8B），字符串等慢哈希缓存；
- **扩容阈值预计算**（`_M_next_resize` 同款）：插入热路径一次整数比较，
  不做浮点除法；
- multi 插入挂到等价区间末尾，保证 `equal_range` 元素在链上连续。

### 无锁队列（concurrent/）
- **SPSC**：单调递增索引 + 掩码定位，容量全部用满；head/tail 各占一条
  缓存行；
  release/acquire 配对发布元素构造；
- **MPSC**：Vyukov 链式——生产者一次 `exchange` 定序 + release 补链；
  消费者独占 tail，遇"已交换未补链"中间态返回暂时性失败；
  节点内存走可插拔分配器，配合 `fixed_size_allocator` 吞吐翻倍。

### list 
- 基于哨兵节点的双向链表

### deque
- 基于两级结构，块槽+块

## 基准（本地测试，min-of-3，比值越小越快）

| 项目 | 结果 |
|---|---|
| vector 预留 push_back / 随机访问 vs libstdc++ | x0.65 / x1.02 |
| list push_back 1M + sort vs libstdc++ | x0.65 |
| deque 两端操作 + 扫描 vs libstdc++ | x1.00 |
| hashmap\<int,int\> 混合操作 vs libstdc++ | x1.1~1.2 |
| hashmap\<string,int\> vs libstdc++ | x1.2 |
| 固定尺寸池：list push/pop vs 默认分配器 | x0.34（约 3 倍） |
| 固定尺寸池：hashmap insert/erase vs 默认 | x0.42（约 2.4 倍） |
| SPSC 1P1C 吞吐 | 约 680 Mops/s（互斥锁队列的约 50 倍） |
| MPSC 2P1C + 低延迟分配器 | 约 57 Mops/s（互斥锁队列的 3 倍以上） |

## 测试与验证

- 49 个用例，含与 std 容器的随机操作序列差分对拍；
- ASan + UBSan 全量干净；无锁队列经 TSan 验证无数据竞争；
- 并发完整性：SPSC 严格保序 200 万元素；MPSC 4 生产者 100 万元素
  无丢失、无重复、单生产者内保序。

## 已知取舍

- 哈希表迭代器为前向迭代器（单链表结构决定）；
- `fixed_size_allocator` 线程亲和（refcount 非原子），多线程每线程一池；
- MPSC `try_pop` 的 false 含"暂时性失败"语义，调用方需重试。
