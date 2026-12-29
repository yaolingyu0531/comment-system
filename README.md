# 数据结构课程作业：模拟抖音评论系统实现

本项目根据课程文档实现了一个基于 **C 语言** 的简易评论系统，使用 **多叉树（N-ary Tree）** 表示评论与回复的嵌套关系。

在文档要求的核心功能之外，还完成了文档中列出的扩展功能：按点赞数排序、按时间排序、保存到文件、从文件加载、树形图可视化显示。

## 目录结构

```
comment-system/
├── README.md
├── comments/
│   └── comment_system.c
└── tests/
    └── test_comment_system.py
```

## 编译与运行

### Windows（MinGW gcc / Dev-C++）

```bash
cd comments
gcc comment_system.c -o comment_system.exe -fexec-charset=GBK
./comment_system.exe
```

> 如果终端使用 UTF-8 编码（如 Windows Terminal），可以去掉 `-fexec-charset=GBK`：
>
> ```bash
> gcc comment_system.c -o comment_system.exe
> ```

### Linux / macOS

```bash
cd comments
gcc comment_system.c -o comment_system -Wall -Wextra -Wpedantic -std=c11
./comment_system
```

## 功能

### 文档要求的核心功能

1. **添加主评论**：添加一条主评论（多叉树的根节点）
2. **添加回复**：对指定 ID 的评论添加回复，支持多层嵌套（最大嵌套深度 `MAX_DEPTH` = 3）
3. **显示所有评论**：以前序遍历输出树形缩进结构，展示所有主评论及其回复
4. **查找评论**：
   - 根据 ID 查找
   - 根据作者查找（输出该作者的所有评论）
5. **删除评论**：按 ID 删除评论并级联删除其所有回复
6. **点赞评论**：给指定评论点赞
7. **统计信息**：主评论数量、总评论数量、平均每主评论回复数、评论树最大层数

### 扩展功能

8. **按点赞数排序**：主评论及每层回复分别按点赞数从高到低排序（稳定排序）
9. **按时间排序**：主评论及每层回复分别按时间从新到旧排序（稳定排序）
10. **保存到文件**：保存完整评论森林；默认文件名为 `comments_data.txt`，也可以输入其他文件名
11. **从文件加载**：从文件恢复评论树；加载成功后才替换当前数据，加载失败不会破坏当前数据
12. **树形图显示**：使用 `├──`、`└──`、`│` 等连接符显示更直观的树形结构
0. **退出程序**：释放所有动态分配的内存

## 数据结构

- `CommentNode` — 多叉树节点：评论 ID、内容、作者、时间戳、点赞数、父节点指针、子节点指针数组、子节点数量/容量、嵌套深度
- `CommentSystem` — 评论系统：主评论数组（森林）、主评论数量/容量、下一个可用评论 ID

## 主要函数

| 模块 | 函数 |
| --- | --- |
| 树的基本操作 | `createCommentNode`、`addReply`、`initCommentSystem`、`addRootComment` |
| 树的遍历 | `displayComment`（前序遍历）、`postOrderTraverse`（后序遍历）、`displayAllComments`、`displayCommentVisualTree` |
| 查找操作 | `findCommentById`、`findCommentInSystem`、`findCommentsByAuthor` |
| 删除操作 | `removeFromParent`、`deleteComment`、`deleteCommentFromSystem` |
| 统计和辅助功能 | `countAllComments`、`countTotalComments`、`getTreeDepth`、`likeComment`、`inputCommentInfo` |
| 排序扩展 | `sortCommentsByLikes`、`sortCommentsByTime` |
| 文件扩展 | `saveCommentSystem`、`loadCommentSystem` |
| 菜单与内存管理 | `showMainMenu`、`showSearchMenu`、`destroyCommentSystem` |
| 输入辅助 | `readLine`、`readInt`、`readLineFromFile`、`consumeRecordNewline` |
| 其他 | `main` |

## 数据文件格式

保存文件是文本格式 `COMMENT_SYSTEM_V1`，其中作者和评论内容使用长度前缀存储，因此可以安全保存含空格和标点的文本。

```text
COMMENT_SYSTEM_V1
NEXT_ID <int>
ROOT_COUNT <int>
NODE
<id> <timestamp> <likeCount> <authorLen> <contentLen> <childCount>
<author，authorLen 字节>
<content，contentLen 字节>
...（按先序遍历继续记录子节点）
END
```

## 实现说明

- 子节点数组和主评论数组都使用 `realloc` 动态扩容，初始容量为 4，容量不足时翻倍。
- 删除评论时使用后序遍历的递归思路：先删除全部子评论，再释放子节点数组和当前节点，避免内存泄漏。
- 添加回复时检查 `parent->depth >= MAX_DEPTH`，超过最大嵌套深度时拒绝添加；添加失败的新节点会被释放。
- 排序使用稳定的插入排序，只调整同一父节点下的指针顺序，不改变树的父子关系。按点赞数从高到低、按时间从新到旧。
- 保存使用前序遍历写文件；加载时先读入临时 `CommentSystem`，全部校验通过后才替换当前系统，因此损坏文件或不存在的文件不会清空已有数据。
- 加载时有节点数上限 `MAX_LOAD_NODES` 与深度上限检查，防止异常文件造成问题。
- 输入使用 `fgets` 按行读取，去掉行尾换行符；超长行会丢弃剩余字符。评论内容或作者为空时会提示重新输入。
- 菜单选项使用整数解析并校验非法输入；遇到 EOF 时退出并释放内存。
- 程序退出或结束输入时调用 `destroyCommentSystem`，释放整棵评论树和主评论数组。
- 每条评论记录创建时间 `timestamp = time(NULL)`。
- 使用 `gcc -Wall -Wextra -Wpedantic -std=c11` 编译无警告，并通过 `gcc -fanalyzer` 静态检查。

## 自动化测试

仓库附带一个不依赖第三方库的 Python 测试脚本（需要可用的 `gcc` 或 `clang`，也可通过 `CC` 环境变量指定编译器）：

```bash
python tests/test_comment_system.py
```

测试覆盖：核心增删查改、深度限制、点赞、统计、排序、树形图显示、保存/加载及加载失败保护、空输入与非法输入、EOF 退出。

## 更新记录

- 作业提交：完成文档要求的评论系统核心功能（多叉树、菜单、查找、删除、统计等）。
- 完善版：新增排序、文件持久化、树形图可视化；加入非空输入校验、加载失败保护与自动化测试。
