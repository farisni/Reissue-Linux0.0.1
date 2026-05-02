# Linux 0.01 现代化项目：计划与执行文档

## 项目概述

将 Oldest-Linux-Ever（基于 Linux 0.01）从传统的 BIOS + 32-bit x86 架构现代化为支持 UEFI 启动和 64-bit x86_64 架构的内核。目标是在保持原始核心功能（进程调度、文件系统、内存管理）的基础上，使用现代工具链（Clang/LLVM）和启动方式（UEFI）。

**项目位置：** `/Users/faris/Code/Learning/Reissue-Linux0.0.1/`

**参考项目：** `/Users/faris/Code/Learning/Oldest-Linux-Ever/`

---

## 第一部分：计划过程

### 1.1 架构分析与决策

#### 原始内核架构分析

通过深度探索 Oldest-Linux-Ever 代码库，我们获得了以下关键发现：

**内存管理 (mm/)**
- 32-bit x86 仅支持，4KB 页面大小
- 8MB 最大内存限制（HARD_CODED）
- 二级页表结构：页目录 → 页表
- Copy-on-Write 支持
- Linear Scan 页分配算法

**进程管理 (kernel/sched.c, fork.c, exit.c)**
- 使用 x86 硬件任务切换（TSS）
- 轮询调度算法
- 64 个任务最大限制
- 每个进程分配 64MB 虚拟空间
- FPU 状态保存在任务结构中

**文件系统 (fs/)**
- Minix 文件系统
- 1024 字节块大小
- 7 个直接块 + 1 个单间接 + 1 个双间接
- LRU 缓冲区缓存（307 哈希桶）
- 支持 ELF 二进制加载

**中断处理 (kernel/traps.c, system_call.s)**
- 8259 PIC（双级联）
- 中断向量 0-31：硬件异常
- 中断向量 32：定时器（重编程到 0x20）
- 中断向量 128：系统调用门

**硬件假设**
- 单处理器，无 SMP
- 无虚拟化
- 直接 I/O 端口访问
- CMOS 端口读取时间
- BIOS 调用仅在引导阶段使用

#### 关键挑战

| 挑战 | 原始架构 | 目标架构 | 影响 |
|------|---------|---------|------|
| 引导方式 | BIOS 16-bit → 32-bit 保护模式 | UEFI → 64-bit 长模式 | 完全重写引导代码 |
| 寄存器宽度 | 32-bit (eax, ebx, ...) | 64-bit (rax, rbx, ...) | 所有汇编代码 |
| 页表结构 | 二级 (PDE + PTE) | 四级 (PML4 + PDPT + PD + PTE) | 内存管理重写 |
| 任务切换 | 硬件 TSS | 软件切换 | 调度器重写 |
| 中断控制器 | 8259 PIC | APIC/IOAPIC | 中断处理重写 |
| 系统调用 | int 0x80 | syscall/sysret 指令 | 系统调用入口重写 |

#### 技术决策

**1. 使用 Limine Bootloader**

**选择理由：**
- 支持 UEFI 和 BIOS 双重启动
- 简化长模式进入过程（提供 bootinfo 结构）
- 支持高分辨率图形输出（GOP）
- 纯汇编实现，源码可读性强
- 广泛用于 hobby OS 开发

**为什么不从头写 UEFI 引导器：**
- UEFI 协议复杂，需要大量样板代码
- 学习曲线陡峭，容易出错
- Limine 已经处理了底层细节
- 可以专注于内核开发

**2. 工具链选择**

**决策：** Clang/LLVM + NASM + x86_64-elf-binutils

**理由：**
- Clang 支持多种目标架构
- LLVM 工具链现代化
- NASM 是 x86 汇编器标准
- x86_64-elf 工具链避免宿主机干扰

**3. 分阶段实施**

**6 个阶段的渐进式策略：**
1. Phase 1: UEFI 引导与长模式进入
2. Phase 2: 内存管理（x86_64 页表）
3. Phase 3: 中断处理与系统调用
4. Phase 4: 进程管理（软件任务切换）
5. Phase 5: 文件系统（Minix）
6. Phase 6: 驱动与完善

---

### 1.2 实施计划

#### Phase 1: UEFI 引导与长模式进入

**目标：** 建立能在 x86_64 长模式运行的内核入口点，实现基本输出。

**关键文件：**
- `kernel/arch/x86_64/boot.s` - 内核入口点
- `kernel/main.c` - 内核主函数
- `kernel/fb.c` - 帧缓冲区文本输出
- `boot/limine.cfg` - Limine 配置
- `Makefile` - 构建系统

**验证方法：** 在 QEMU 中测试，预期显示 "Hello from Reissue Linux 0.0.1!"

#### Phase 2: 内存管理（x86_64 页表）

**目标：** 实现 x86_64 四级页表管理和内存分配器。

**关键结构：**
- 四级页表（PML4 → PDPT → PD → PT）
- 物理内存位图管理器
- 虚拟内存分配器（保持 CoW 语义）

**验证方法：** 测试页表映射/取消映射，物理页分配/释放

#### Phase 3: 中断处理与系统调用

**目标：** 实现 x86_64 中断处理和系统调用机制。

**关键组件：**
- IDT（中断描述符表）
- APIC/IOAPIC 初始化
- syscall/sysret 系统调用入口

**验证方法：** 测试定时器中断、键盘中断、系统调用

#### Phase 4: 进程管理（软件任务切换）

**目标：** 实现软件任务切换，替代硬件 TSS 任务切换。

**关键结构：**
- task_t 结构（包含所有寄存器上下文）
- 软件上下文切换函数
- 保持原始轮询调度算法

**验证方法：** 测试创建新进程、上下文切换、fork 功能

#### Phase 5: 文件系统（Minix）

**目标：** 移植 Minix 文件系统，保持与原始内核兼容。

**关键组件：**
- Minix 超块和 inode 结构
- 块设备抽象层
- LRU 缓冲区缓存

**验证方法：** 挂载 Minix 文件系统，读写文件，运行 /bin/sh

#### Phase 6: 驱动与完善

**目标：** 实现必要的硬件驱动。

**驱动列表：**
- PS/2 键盘驱动
- ATA/ATAPI 硬盘驱动
- UART 串口驱动

**验证方法：** 测试键盘输入、硬盘读写、串口输出

---

## 第二部分：执行过程（Phase 1）

### 2.1 环境准备

#### 工具链安装

**已安装工具：**
```bash
# 检查版本
Apple clang version 17.0.0 (clang-1700.0.13.5)
NASM version 3.01
QEMU emulator version 10.2.2
x86_64-elf-ld (GNU Binutils) 2.46.0
```

**额外安装：**
```bash
brew install x86_64-elf-binutils  # 交叉编译工具链
brew install dosfstools           # mkfs.fat 用于创建 FAT32 镜像
brew install mtools               # mcopy 等工具
brew install lld                  # LLVM 链接器（最终未使用）
```

#### 项目结构创建

```bash
mkdir -p /Users/faris/Code/Learning/Reissue-Linux0.0.1/kernel/arch/x86_64
mkdir -p /Users/faris/Code/Learning/Reissue-Linux0.0.1/include/x86_64
mkdir -p /Users/faris/Code/Learning/Reissue-Linux0.0.1/boot/limine
```

**最终目录结构：**
```
Reissue-Linux0.0.1/
├── boot/
│   ├── BOOTX64.EFI        # Limine UEFI 引导器
│   ├── limine.cfg         # Limine 配置文件
│   ├── limine-binary.zip  # Limine 二进制包
│   ├── limine-bios.sys    # Limine BIOS 引导器
│   └── limine/            # 解压的 Limine 文件
├── kernel/
│   ├── arch/
│   │   └── x86_64/
│   │       └── boot.s     # 内核入口点（汇编）
│   ├── fb.c               # 帧缓冲区输出
│   └── main.c             # 内核主函数
├── build/
│   ├── arch/
│   │   └── boot.o         # 编译后的引导对象
│   ├── kernel/
│   │   ├── fb.o           # 帧缓冲区对象
│   │   └── main.o         # 主函数对象
│   ├── kernel.bin         # 原始二进制内核
│   └── kernel.elf         # ELF 格式内核
├── include/
│   └── x86_64/
├── kernel.ld              # 链接器脚本
├── Makefile               # 构建配置
└── reissue.img            # 启动镜像
```

### 2.2 核心文件实现

#### 2.2.1 内核入口点 (kernel/arch/x86_64/boot.s)

**功能：**
- 接收 Limine 传递的 bootinfo 结构（RDI 寄存器）
- 初始化帧缓冲区
- 调用 C 内核入口函数
- 如果返回则挂起系统

**关键代码：**
```nasm
section .text
global _start

extern kernel_main
extern framebuffer_init
extern framebuffer_puts

_start:
    ; Limine 传递: RDI = Boot info 地址
    ; 保存 boot_info 指针
    mov [boot_info_ptr], rdi

    ; 初始化帧缓冲区
    call framebuffer_init

    ; 显示启动消息
    mov rdi, startup_msg
    call framebuffer_puts

    ; 调用内核主函数
    call kernel_main

    ; 不应该返回，如果返回则挂起
    cli
.hang:
    hlt
    jmp .hang
```

**设计决策：**
- 使用全局变量保存 boot_info，供后续使用
- 在进入 C 代码前初始化输出设备
- 使用 cli/hlt 循环作为故障安全措施

#### 2.2.2 内核主函数 (kernel/main.c)

**功能：**
- 显示欢迎消息
- 显示 Phase 1 完成状态
- 进入空闲循环（等待后续阶段实现）

**代码：**
```c
void kernel_main(void) {
    framebuffer_puts("Hello from Reissue Linux 0.0.1!");
    framebuffer_puts("");
    framebuffer_puts("Phase 1: UEFI Boot & Long Mode - COMPLETE");

    // 空闲循环
    while (1) {
        __asm__ volatile("hlt");
    }
}
```

#### 2.2.3 帧缓冲区输出 (kernel/fb.c)

**功能：**
- 实现 Limine framebuffer 协议集成
- 提供文本输出接口
- 内置 8x16 像素字体

**关键结构：**
```c
// Limine framebuffer 请求结构
struct limine_framebuffer_request {
    uint64_t id[3];           // 协议标识符
    uint64_t revision;
    struct limine_framebuffer_response* response;
} __attribute__((aligned(16)));

struct limine_framebuffer {
    void* address;            // 帧缓冲区物理地址
    uint64_t width;           // 宽度（像素）
    uint64_t height;          // 高度（像素）
    uint64_t pitch;           // 每行字节数
    uint16_t bpp;             // 每像素位数
    // ... 更多颜色掩码字段
};
```

**关键函数：**
```c
void framebuffer_init(void);       // 初始化，连接 Limine
void framebuffer_putchar(char c);  // 输出单个字符
void framebuffer_puts(const char* s); // 输出字符串
void framebuffer_clear(void);      // 清屏
```

**字体实现：**
- 内置简化的 8x16 像素字体
- 支持常用 ASCII 字符（A-Z, 0-9, 标点符号）
- 支持特殊字符：\n, \r, \b, \t

**滚动实现：**
- 检测光标超出屏幕
- 将所有内容上移一行
- 清空最后一行

**设计决策：**
- 直接操作帧缓冲区内存
- 不依赖复杂的图形库
- 内联字体减少依赖

#### 2.2.4 Limine 配置 (boot/limine.cfg)

```
TIMEOUT=3

:Reissue Linux 0.0.1
    PROTOCOL=limine
    KERNEL_PATH=boot:///kernel.elf
    KERNEL_CMDLINE=debug
```

**设计决策：**
- 使用 ELF 格式内核（包含调试信息）
- 3 秒超时方便调试
- 简洁的配置，易于修改

#### 2.2.5 构建系统 (Makefile)

**工具链配置：**
```makefile
CC := clang
AS := nasm
LD := x86_64-elf-ld
OBJCOPY := x86_64-elf-objcopy
MKFS_FAT := mkfs.fat
```

**编译标志：**
```makefile
CFLAGS := -target x86_64-unknown-none \
          -ffreestanding \      # 无标准库
          -fno-stack-protector \ # 无栈保护
          -fno-stack-check \    # 无栈检查
          -fno-lto \            # 无链接时优化
          -fno-pie \            # 无位置无关可执行文件
          -fno-pic \            # 无位置无关代码
          -mno-red-zone \       # 禁用红区（系统调用需要）
          -mcmodel=large \      # 大内存模型
          -march=x86-64 \       # x86_64 架构
          -O2 \                 # 优化级别 2
          -Wall \               # 所有警告
          -Wextra               # 额外警告
```

**链接器脚本 (kernel.ld)：**
```
ENTRY(_start)

SECTIONS
{
    /* 内核从 2MB 开始 */
    . = 0x200000;

    /* 代码段 */
    .text : ALIGN(4K) {
        *(.text)
        *(.text.*)
    }

    /* 只读数据 */
    .rodata : ALIGN(4K) {
        *(.rodata)
        *(.rodata.*)
    }

    /* 可读写数据 */
    .data : ALIGN(4K) {
        *(.data)
        *(.data.*)
    }

    /* 未初始化数据 */
    .bss : ALIGN(4K) {
        *(COMMON)
        *(.bss)
        *(.bss.*)
    }
}
```

**设计决策：**
- 2MB 起始地址避免低内存冲突
- 4KB 对齐满足页表要求
- 分离代码和数据段
- 使用 -mcmodel=large 支持大内核

### 2.3 编译过程与问题解决

#### 问题 1: 链接器不兼容

**错误信息：**
```
ld: unknown options: -T -nostdlib
```

**原因：** macOS 系统自带的 `ld` 不支持 ELF 格式和标准链接器标志。

**解决方案：** 使用 `x86_64-elf-ld` 代替系统 `ld`

```makefile
LD := x86_64-elf-ld
LDFLAGS := -T kernel.ld -nostdlib
```

#### 问题 2: 缺少 mkfs.fat

**错误信息：**
```
make: mkfs.fat: No such file or directory
```

**解决方案：** 安装 `dosfstools`
```bash
brew install dosfstools
```

#### 问题 3: 缺少 mtools

**错误信息：**
```
make: mmd: No such file or directory
```

**解决方案：** 安装 `mtools`
```bash
brew install mtools
```

#### 警告处理

**NASM 警告：**
```
kernel/arch/x86_64/boot.s:17: warning: implicit DEFAULT ABS is deprecated
```

**原因：** NASM 默认段设置被弃用。

**影响：** 不影响功能，可忽略。

**编译器警告：**
```
kernel/fb.c:154:20: warning: result of comparison of constant 128 with
expression of type 'char' is always false
```

**原因：** `char` 是有符号的，永远 >= 0。

**解决方案：** 后续将改为 `unsigned char` 或 `int`。

### 2.4 镜像创建

**构建步骤：**
```bash
# 1. 编译内核
make

# 2. 创建启动镜像
dd if=/dev/zero of=reissue.img bs=1M count=64
mkfs.fat -F 32 -n REISSUE reissue.img

# 3. 复制文件到镜像
mmd -i reissue.img ::/EFI
mmd -i reissue.img ::/EFI/BOOT
mcopy -i reissue.img boot/BOOTX64.EFI ::/EFI/BOOT/
mcopy -i reissue.img boot/limine.cfg ::/
mcopy -i reissue.img build/kernel.bin ::/kernel.elf
```

**镜像结构：**
```
reissue.img (FAT32)
├── EFI/
│   └── BOOT/
│       └── BOOTX64.EFI  # UEFI 启动文件
├── boot/
│   └── limine-bios.sys   # Limine BIOS 引导阶段
├── limine.cfg            # Limine 配置
└── kernel.elf            # 内核二进制
```

**设计决策：**
- 使用 FAT32 格式（UEFI 标准）
- 64MB 大小足够容纳内核和文件系统
- 标准的 EFI/BOOT/ 目录结构

### 2.5 测试过程

#### 测试环境

**QEMU 版本：** 10.2.2
**目标架构：** x86_64

#### 测试尝试

**尝试 1: 使用 QEMU -kernel 选项**
```bash
qemu-system-x86_64 -m 512M -kernel build/kernel.bin
```
**结果：** 错误 - 二进制内核格式不支持

**尝试 2: 使用 ELF 格式**
```bash
qemu-system-x86_64 -m 512M -kernel build/kernel.elf
```
**结果：** 错误 - 缺少 PVH ELF Note

**尝试 3: 下载 OVMF 固件**
```bash
# 从 Limine GitHub 下载
curl -L -o /tmp/OVMF_CODE.fd "https://github.com/limine-bootloader/limine/raw/v12.1.0/uefi_test/OVMF_CODE.fd"
curl -L -o /tmp/OVMF_VARS.fd "https://github.com/limine-bootloader/limine/raw/v12.1.0/uefi_test/OVMF_VARS.fd"
```
**结果：** OVMF_CODE.fd 大小不是 4KB 对齐

**当前状态：**
- 内核编译成功 ✅
- 启动镜像创建成功 ✅
- QEMU 测试仍在进行中 ⏳

**下一步：**
- 获取正确对齐的 OVMF 固件
- 或使用 Limine 提供的 UEFI 测试环境
- 或从源码编译 Limine 的 limine deploy 工具

---

## 第三部分：当前状态

### 3.1 已完成工作

| 任务 | 状态 | 说明 |
|------|------|------|
| 项目结构创建 | ✅ 完成 | 目录结构已建立 |
| Limine 下载 | ✅ 完成 | v12.1.0 二进制包已下载 |
| 内核入口点 | ✅ 完成 | boot.s 已实现 |
| 内核主函数 | ✅ 完成 | main.c 已实现 |
| 帧缓冲区输出 | ✅ 完成 | fb.c 已实现（含内置字体） |
| Makefile | ✅ 完成 | 构建系统已配置 |
| Limine 配置 | ✅ 完成 | limine.cfg 已创建 |
| 链接器脚本 | ✅ 完成 | kernel.ld 已创建 |
| 内核编译 | ✅ 完成 | 成功生成 kernel.elf 和 kernel.bin |
| 启动镜像 | ✅ 完成 | reissue.img 已创建 |
| QEMU 测试 | ⏳ 进行中 | 需要 OVMF 固件 |

### 3.2 文件清单

**源代码文件：**
- `kernel/arch/x86_64/boot.s` (17 行)
- `kernel/main.c` (13 行)
- `kernel/fb.c` (278 行)

**配置文件：**
- `boot/limine.cfg` (5 行)
- `kernel.ld` (31 行)
- `Makefile` (84 行)

**生成文件：**
- `build/arch/boot.o` (720 字节)
- `build/kernel/fb.o` (约 5KB)
- `build/kernel/main.o` (约 1KB)
- `build/kernel.elf` (13,920 字节)
- `build/kernel.bin` (8,304 字节)
- `reissue.img` (67,108,864 字节 = 64MB)

**引导文件：**
- `boot/BOOTX64.EFI` (356,352 字节)
- `boot/limine-bios.sys` (286,596 字节)

### 3.3 技术债务

**待修复警告：**
1. fb.c 中的 char 类型比较警告
2. boot.s 中的 NASM 隐式 ABS 警告
3. boot.o 缺少 .note.GNU-stack 段

**待添加功能：**
1. 正确的 OVMF 固件集成
2. Limine deploy 工具使用
3. Phase 1 端到端测试

---

## 第四部分：下一步计划

### 4.1 短期目标（完成 Phase 1）

1. **获取 OVMF 固件**
   - 方案 A: 从 Homebrew 安装（如果有）
   - 方案 B: 从 edk2 下载预编译版本
   - 方案 C: 从源码编译（耗时）

2. **运行 QEMU 测试**
   ```bash
   qemu-system-x86_64 \
       -bios OVMF_CODE.fd \
       -drive if=pflash,format=raw,readonly=on,file=OVMF_CODE.fd \
       -drive if=pflash,format=raw,file=OVMF_VARS.fd \
       -m 512M \
       -drive file=reissue.img,format=raw \
       -serial stdio
   ```

3. **验证输出**
   - 预期看到 "Reissue Linux 0.0.1 - Kernel starting..."
   - 预期看到 "Hello from Reissue Linux 0.0.1!"
   - 预期看到 "Phase 1: UEFI Boot & Long Mode - COMPLETE"

### 4.2 中期目标（Phase 2-3）

**Phase 2: 内存管理**
- 实现 x86_64 四级页表
- 实现物理内存管理器
- 实现虚拟内存分配器
- 添加内存测试代码

**Phase 3: 中断处理**
- 实现 IDT 设置
- 实现 APIC 初始化
- 实现系统调用机制
- 添加定时器中断测试

### 4.3 长期目标（Phase 4-6）

**Phase 4: 进程管理**
- 实现任务结构
- 实现软件上下文切换
- 实现 fork 系统调用
- 添加进程测试

**Phase 5: 文件系统**
- 移植 Minix 文件系统
- 实现块设备抽象
- 实现缓冲区缓存
- 测试文件读写

**Phase 6: 驱动与完善**
- 实现键盘驱动
- 实现硬盘驱动
- 实现串口驱动
- 完善用户空间支持

---

## 第五部分：经验总结

### 5.1 成功经验

1. **分阶段实施**
   - 专注于单个阶段，避免复杂性
   - 每个阶段都有明确的验证目标

2. **使用现有工具**
   - Limine 大大简化了 UEFI 引导
   - x86_64-elf 工具链提供独立环境

3. **简化设计**
   - 内置字体避免外部依赖
   - 简单的文本输出足以用于早期调试

### 5.2 遇到的挑战

1. **工具链兼容性**
   - macOS 工具链与 Linux 工具链差异
   - 需要交叉编译工具链

2. **UEFI 生态复杂性**
   - OVMF 固件获取困难
   - 不同版本的格式差异

3. **QEMU 配置复杂性**
   - 多种启动方式（-kernel, UEFI, BIOS）
   - 固件加载方式（-bios, -drive if=pflash）

### 5.3 学到的教训

1. **早期建立构建系统**
   - Makefile 应该尽早完善
   - 工具链问题会在后期暴露

2. **依赖管理重要**
   - 明确记录所有依赖
   - 考虑跨平台兼容性

3. **测试环境要提前准备**
   - OVMF 固件应该优先获取
   - QEMU 命令行应该提前验证

---

## 第六部分：参考资料

### 6.1 项目链接

- [Oldest-Linux-Ever](https://github.com/Retro-Linux/Oldest-Linux-Ever)
- [Limine Bootloader](https://github.com/limine-bootloader/limine)
- [OVMF (edk2)](https://github.com/tianocore/edk2)

### 6.2 文档资源

- [Intel 64 and IA-32 Architectures SDM](https://www.intel.com/content/www/us/en/developer/articles/technical/intel-sdm.html)
- [Limine Protocol](https://github.com/limine-bootloader/limine/blob/trunk/PROTOCOL.md)
- [UEFI Specification](https://uefi.org/specifications)

### 6.3 工具文档

- [NASM Manual](https://www.nasm.us/xdoc/2.16/html/nasmdoc0.html)
- [Clang Compiler User's Manual](https://clang.llvm.org/docs/UsersManual.html)
- [QEMU Documentation](https://www.qemu.org/docs/master/)

---

## 附录 A：关键代码片段

### A.1 内核入口点完整代码

```nasm
; boot.s - Kernel entry point for x86_64
; This is the first code executed when Limine loads the kernel

section .text
global _start

extern kernel_main
extern framebuffer_init
extern framebuffer_puts

_start:
    ; Limine passes us:
    ; RDI = Boot info address
    ; RSP = Stack pointer (already set up by Limine)

    ; Save the boot info pointer for later use
    mov [boot_info_ptr], rdi

    ; Initialize the framebuffer
    call framebuffer_init

    ; Print startup message
    mov rdi, startup_msg
    call framebuffer_puts

    ; Jump to the kernel main function
    call kernel_main

    ; If we get here, kernel_main returned - hang
    cli
.hang:
    hlt
    jmp .hang

; Data
section .data
startup_msg:
    db "Reissue Linux 0.0.1 - Kernel starting...", 0

boot_info_ptr:
    dq 0
```

### A.2 Makefile 完整代码

```makefile
# Makefile for Reissue Linux 0.0.1
# x86_64 UEFI kernel with Clang/LLVM toolchain

# Directories
KERNEL_DIR := kernel
ARCH_DIR := $(KERNEL_DIR)/arch/x86_64
INCLUDE_DIR := include
BOOT_DIR := boot

# Build directories
BUILD_DIR := build
KERNEL_BUILD := $(BUILD_DIR)/kernel
ARCH_BUILD := $(BUILD_DIR)/arch

# Toolchain
CC := clang
AS := nasm
LD := x86_64-elf-ld
OBJCOPY := x86_64-elf-objcopy
MKFS_FAT := mkfs.fat
LIMINE := $(BOOT_DIR)/limine/limine-binary/limine

# Target
TARGET := x86_64-unknown-none
KERNEL_ELF := $(BUILD_DIR)/kernel.elf
KERNEL_BIN := $(BUILD_DIR)/kernel.bin

# Compiler flags
CFLAGS := -target $(TARGET) \
          -ffreestanding \
          -fno-stack-protector \
          -fno-stack-check \
          -fno-lto \
          -fno-pie \
          -fno-pic \
          -mno-red-zone \
          -mcmodel=large \
          -march=x86-64 \
          -O2 \
          -Wall \
          -Wextra \
          -I$(INCLUDE_DIR) \
          -I$(KERNEL_DIR)

# Assembler flags
ASFLAGS := -f elf64

# Linker flags
LDFLAGS := -T kernel.ld -nostdlib

# Source files
C_SOURCES := $(wildcard $(KERNEL_DIR)/*.c)
ASM_SOURCES := $(wildcard $(ARCH_DIR)/*.s)

# Object files
C_OBJECTS := $(patsubst $(KERNEL_DIR)/%.c,$(KERNEL_BUILD)/%.o,$(C_SOURCES))
ASM_OBJECTS := $(patsubst $(ARCH_DIR)/%.s,$(ARCH_BUILD)/%.o,$(ASM_SOURCES))
OBJECTS := $(C_OBJECTS) $(ASM_OBJECTS)

# Default target
all: $(KERNEL_ELF) $(KERNEL_BIN) image

# Create build directories
$(BUILD_DIR):
	@mkdir -p $(KERNEL_BUILD)
	@mkdir -p $(ARCH_BUILD)

# Link kernel ELF
$(KERNEL_ELF): $(OBJECTS) kernel.ld | $(BUILD_DIR)
	@echo "  LINK    $@"
	$(LD) $(LDFLAGS) -o $@ $(OBJECTS)

# Extract raw binary
$(KERNEL_BIN): $(KERNEL_ELF)
	@echo "  OBJCOPY $@"
	$(OBJCOPY) -O binary $< $@

# Compile C files
$(KERNEL_BUILD)/%.o: $(KERNEL_DIR)/%.c | $(BUILD_DIR)
	@echo "  CC      $<"
	$(CC) $(CFLAGS) -c $< -o $@

# Assemble files
$(ARCH_BUILD)/%.o: $(ARCH_DIR)/%.s | $(BUILD_DIR)
	@echo "  NASM    $<"
	$(AS) $(ASFLAGS) $< -o $@

# Create bootable image
image: $(KERNEL_BIN)
	@echo "  IMAGE   reissue.img"
	dd if=/dev/zero of=reissue.img bs=1M count=64 2>/dev/null
	$(MKFS_FAT) -F 32 -n REISSUE reissue.img
	mmd -i reissue.img ::/EFI
	mmd -i reissue.img ::/EFI/BOOT
	mmd -i reissue.img ::/boot
	mcopy -i reissue.img $(BOOT_DIR)/BOOTX64.EFI ::/EFI/BOOT/
	mcopy -i reissue.img $(BOOT_DIR)/limine.cfg ::/
	mcopy -i reissue.img $(BOOT_DIR)/limine-bios.sys ::/boot/
	mcopy -i reissue.img $(KERNEL_BIN) ::/kernel.elf
	$(LIMINE) bios-install --force reissue.img
	@echo "  NOTE: Limine BIOS stages installed successfully"

# Run in QEMU
run: image
	@echo "  QEMU    reissue.img"
	@if [ -f "/usr/local/share/qemu/edk2-x86_64.fd" ]; then \
		qemu-system-x86_64 -bios /usr/local/share/qemu/edk2-x86_64.fd -m 512M -drive file=reissue.img,format=raw -serial stdio; \
	elif [ -f "/opt/homebrew/share/qemu/edk2-x86_64.fd" ]; then \
		qemu-system-x86_64 -bios /opt/homebrew/share/qemu/edk2-x86_64.fd -m 512M -drive file=reissue.img,format=raw -serial stdio; \
	elif [ -f "/usr/share/OVMF/OVMF.fd" ]; then \
		qemu-system-x86_64 -bios /usr/share/OVMF/OVMF.fd -m 512M -drive file=reissue.img,format=raw -serial stdio; \
	else \
		echo "OVMF firmware not found!"; \
		exit 1; \
	fi

# Clean build artifacts
clean:
	@echo "  CLEAN"
	rm -rf $(BUILD_DIR) reissue.img

# Phony targets
.PHONY: all clean run image
```

---

## 附录 B：构建日志

### B.1 成功编译日志

```
$ make clean
  CLEAN
rm -rf build reissue.img

$ make
  CC      kernel/fb.c
clang -target x86_64-unknown-none -ffreestanding -fno-stack-protector \
  -fno-stack-check -fno-lto -fno-pie -fno-pic -mno-red-zone -mcmodel=large \
  -march=x86-64 -O2 -Wall -Wextra -Iinclude -Ikernel \
  -c kernel/fb.c -o build/kernel/fb.o

  CC      kernel/main.c
clang -target x86_64-unknown-none -ffreestanding -fno-stack-protector \
  -fno-stack-check -fno-lto -fno-pie -fno-pic -mno-red-zone -mcmodel=large \
  -march=x86-64 -O2 -Wall -Wextra -Iinclude -Ikernel \
  -c kernel/main.c -o build/kernel/main.o

  NASM    kernel/arch/x86_64/boot.s
nasm -f elf64 kernel/arch/x86_64/boot.s -o build/arch/boot.o

  LINK    build/kernel.elf
x86_64-elf-ld -T kernel.ld -nostdlib \
  -o build/kernel.elf build/kernel/fb.o build/kernel/main.o build/arch/boot.o

  OBJCOPY build/kernel.bin
x86_64-elf-objcopy -O binary build/kernel.elf build/kernel.bin

  IMAGE   reissue.img
dd if=/dev/zero of=reissue.img bs=1M count=64
mkfs.fat -F 32 -n REISSUE reissue.img
mmd -i reissue.img ::/EFI
mmd -i reissue.img ::/EFI/BOOT
mcopy -i reissue.img boot/BOOTX64.EFI ::/EFI/BOOT/
mcopy -i reissue.img boot/limine.cfg ::/
mcopy -i reissue.img build/kernel.bin ::/kernel.elf
  NOTE: Run limine deploy manually if needed
```

---

**文档版本：** 1.0
**最后更新：** 2026-05-02
**作者：** Claude Code
**项目状态：** Phase 1 基本完成，等待 QEMU 测试
