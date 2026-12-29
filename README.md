# 数据结构课程作业：模拟抖音评论系统实现

本项目根据课程文档实现了一个基于 **C 语言** 的简易评论系统，使用 **多叉树（N-ary Tree）** 表示评论与回复的嵌套关系。

## 目录结构

```
comment-system/
├── README.md
└── comments/
    └── comment_system.c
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
gcc comment_system.c -o comment_system -Wall -Wextra -std=c11
./comment_system
```

## 功能

主菜单提供以下功能：

1. **添加主评论**：添加一条主评论（多叉树的根节点）
2. **添加回复**：对指定 ID 的评论添加回复，支持多层嵌套（最大嵌套深度 `MAX_DEPTH` = 3）
3. **显示所有评论**：以前序遍历输出树形缩进结构，展示所有主评论及其回复
4. **查找评论**：
   - 根据 ID 查找
   - 根据作者查找（输出该作者的所有评论）
5. **删除评论**：按 ID 删除评论并级联删除其所有回复
6. **点赞评论**：给指定评论点赞
7. **统计信息**：主评论数量、总评论数量、平均每主评论回复数、评论树最大层数
8. **退出程序**：释放所有动态分配的内存

## 数据结构

- `CommentNode` — 多叉树节点：评论 ID、内容、作者、时间戳、点赞数、父节点指针、子节点指针数组、子节点数量/容量、嵌套深度
- `CommentSystem` — 评论系统：主评论数组（森林）、主评论数量/容量、下一个可用评论 ID

## 主要函数

| 模块 | 函数 |
| --- | --- |
| 树的基本操作 | `createCommentNode`、`addReply`、`initCommentSystem`、`addRootComment` |
| 树的遍历 | `displayComment`（前序遍历）、`postOrderTraverse`（后序遍历）、`displayAllComments` |
| 查找操作 | `findCommentById`、`findCommentInSystem`、`findCommentsByAuthor` |
| 删除操作 | `removeFromParent`、`deleteComment`、`deleteCommentFromSystem` |
| 统计和辅助功能 | `countAllComments`、`countTotalComments`、`getTreeDepth`、`likeComment`、`inputCommentInfo` |
| 菜单 | `showMainMenu`、`showSearchMenu` |
| 其他 | `main`、`destroyCommentSystem`、`readLine`、`readInt` |

## 实现说明

- 子节点数组使用 `realloc` 动态扩容，初始容量为 4，每次容量不足时翻倍。
- 删除评论时使用后序遍历的递归思路：先删除全部子评论，再释放子节点数组和当前节点，避免内存泄漏。
- 添加回复时检查 `parent->depth >= MAX_DEPTH`，超过最大嵌套深度时拒绝添加。
- 输入使用 `fgets` 按行读取，去掉行尾换行符；对超长行会丢弃剩余字符，避免影响下一次输入。
- 菜单选项使用整数解析并校验非法输入；遇到 EOF 时退出并释放内存。
- 程序退出或结束输入时调用 `destroyCommentSystem`，释放整棵评论树和主评论数组。
- 每条评论记录创建时间 `timestamp = time(NULL)`。
