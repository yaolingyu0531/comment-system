/*
 * 数据结构课程作业：模拟抖音评论系统实现
 *
 * 使用多叉树（N-ary Tree）实现评论的嵌套显示、添加回复、查找、删除、点赞和统计。
 * 主评论构成森林，每条主评论及其所有回复构成一棵多叉树。
 * 扩展功能：按点赞数/时间排序、保存到文件、从文件加载、树形图可视化显示。
 *
 * 编译（Linux / macOS / UTF-8 终端）：
 *   gcc comment_system.c -o comment_system
 * 编译（Windows + MinGW，GBK 控制台）：
 *   gcc comment_system.c -o comment_system.exe -fexec-charset=GBK
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <errno.h>
#include <limits.h>

#define MAX_CONTENT_LEN 512       /* 评论内容最大长度 */
#define MAX_AUTHOR_LEN 64         /* 作者名称最大长度 */
#define MAX_DEPTH 3               /* 最大嵌套深度（抖音限制3层） */
#define INIT_CHILDREN_CAPACITY 4  /* 初始子节点数组容量 */
#define DEFAULT_DATA_FILE "comments_data.txt"  /* 默认的保存/加载文件名 */
#define MAX_LOAD_NODES 100000     /* 读取文件时允许的最大节点数（防止异常数据） */

/* 评论节点结构体（多叉树节点） */
typedef struct CommentNode {
    int id;                          /* 评论ID（唯一标识） */
    char content[MAX_CONTENT_LEN];   /* 评论内容 */
    char author[MAX_AUTHOR_LEN];     /* 作者名称 */
    time_t timestamp;                /* 时间戳 */
    int likeCount;                   /* 点赞数 */

    /* 树结构部分 */
    struct CommentNode* parent;       /* 父节点指针（NULL表示主评论） */
    struct CommentNode** children;    /* 子节点数组（动态分配） */
    int childCount;                   /* 当前子节点数量 */
    int childCapacity;                /* 子节点数组容量 */
    int depth;                        /* 嵌套深度（0表示主评论） */
} CommentNode;

/* 评论系统结构体（管理所有评论） */
typedef struct {
    CommentNode** rootComments;       /* 主评论数组（森林） */
    int rootCount;                    /* 主评论数量 */
    int rootCapacity;                 /* 主评论数组容量 */
    int nextId;                       /* 下一个可用的评论ID */
} CommentSystem;

/* ==================== 输入辅助函数 ==================== */

/* 读取一行文本：去掉行尾换行符，丢弃超长行的剩余字符；EOF时返回0 */
static int readLine(char* buffer, size_t size) {
    size_t len;

    if (buffer == NULL || size == 0) {
        return 0;
    }
    if (fgets(buffer, (int)size, stdin) == NULL) {
        buffer[0] = '\0';
        return 0;
    }

    len = strlen(buffer);
    if (len > 0 && buffer[len - 1] == '\n') {
        buffer[--len] = '\0';
        if (len > 0 && buffer[len - 1] == '\r') {
            buffer[--len] = '\0';
        }
    } else {
        int ch;
        while ((ch = getchar()) != '\n' && ch != EOF) {
            /* 丢弃超长输入行的剩余部分 */
        }
        if (len > 0 && buffer[len - 1] == '\r') {
            buffer[--len] = '\0';
        }
    }
    return 1;
}

/* 读取一个整数，成功返回1；遇到输入结束（EOF）返回0 */
static int readInt(int* value) {
    char line[128];

    if (value == NULL) {
        return 0;
    }

    while (1) {
        char* end = NULL;
        long parsed;

        if (!readLine(line, sizeof(line))) {
            return 0;
        }

        errno = 0;
        parsed = strtol(line, &end, 10);
        while (end != NULL && (*end == ' ' || *end == '\t' || *end == '\r')) {
            end++;
        }
        if (end != NULL && end != line && *end == '\0' &&
            errno != ERANGE && parsed >= INT_MIN && parsed <= INT_MAX) {
            *value = (int)parsed;
            return 1;
        }

        printf("无效的输入，请输入数字：");
    }
}

/* ==================== 树的基本操作 ==================== */

/* 创建新的评论节点 */
CommentNode* createCommentNode(int id, const char* content, const char* author) {
    CommentNode* node = (CommentNode*)malloc(sizeof(CommentNode));
    if (node == NULL) {
        printf("内存分配失败！\n");
        return NULL;
    }

    /* 初始化基本字段 */
    node->id = id;
    snprintf(node->content, sizeof(node->content), "%s", content == NULL ? "" : content);
    snprintf(node->author, sizeof(node->author), "%s", author == NULL ? "" : author);
    node->timestamp = time(NULL);
    node->likeCount = 0;

    /* 初始化树结构字段 */
    node->parent = NULL;
    node->children = NULL;
    node->childCount = 0;
    node->childCapacity = 0;
    node->depth = 0;

    return node;
}

/* 添加回复（建立父子关系） */
int addReply(CommentNode* parent, CommentNode* reply) {
    int newCapacity;

    if (parent == NULL || reply == NULL) {
        return 0;
    }

    /* 检查深度限制 */
    if (parent->depth >= MAX_DEPTH) {
        printf("超过最大嵌套深度（%d层）！无法添加回复。\n", MAX_DEPTH);
        return 0;
    }

    /* 检查是否需要扩展数组 */
    if (parent->childCount >= parent->childCapacity) {
        CommentNode** newChildren;
        newCapacity = (parent->childCapacity == 0)
                          ? INIT_CHILDREN_CAPACITY
                          : parent->childCapacity * 2;

        newChildren = (CommentNode**)realloc(
            parent->children,
            (size_t)newCapacity * sizeof(CommentNode*)
        );
        if (newChildren == NULL) {
            printf("内存扩展失败！\n");
            return 0;
        }
        parent->children = newChildren;
        parent->childCapacity = newCapacity;
    }

    /* 建立父子关系 */
    parent->children[parent->childCount] = reply;
    reply->parent = parent;
    reply->depth = parent->depth + 1;
    parent->childCount++;

    printf("回复添加成功！\n");
    return 1;
}

/* 初始化评论系统 */
void initCommentSystem(CommentSystem* system) {
    if (system == NULL) {
        return;
    }
    system->rootComments = NULL;
    system->rootCount = 0;
    system->rootCapacity = 0;
    system->nextId = 1;
}

/* 添加主评论 */
int addRootComment(CommentSystem* system, CommentNode* comment) {
    int newCapacity;

    if (system == NULL || comment == NULL) {
        return 0;
    }

    /* 检查是否需要扩展数组 */
    if (system->rootCount >= system->rootCapacity) {
        CommentNode** newRoots;
        newCapacity = (system->rootCapacity == 0)
                          ? INIT_CHILDREN_CAPACITY
                          : system->rootCapacity * 2;

        newRoots = (CommentNode**)realloc(
            system->rootComments,
            (size_t)newCapacity * sizeof(CommentNode*)
        );
        if (newRoots == NULL) {
            printf("内存扩展失败！\n");
            return 0;
        }
        system->rootComments = newRoots;
        system->rootCapacity = newCapacity;
    }

    /* 确保是主评论 */
    comment->parent = NULL;
    comment->depth = 0;

    /* 添加到主评论数组 */
    system->rootComments[system->rootCount] = comment;
    system->rootCount++;

    printf("主评论添加成功！\n");
    return 1;
}

/* ==================== 树的遍历 ==================== */

/* 前序遍历：先显示当前评论，再显示子评论 */
void displayComment(CommentNode* node, int indent) {
    int i;

    if (node == NULL) {
        return;
    }

    /* 打印缩进（表示层级） */
    for (i = 0; i < indent; i++) {
        printf("  ");  /* 每层缩进2个空格 */
    }

    /* 显示评论内容 */
    printf("[%s] %s (点赞: %d, ID: %d)\n",
           node->author,
           node->content,
           node->likeCount,
           node->id);

    /* 递归显示所有子评论 */
    for (i = 0; i < node->childCount; i++) {
        displayComment(node->children[i], indent + 1);
    }
}

/* 后序遍历：先处理子节点，再处理当前节点 */
void postOrderTraverse(CommentNode* node, void (*visit)(CommentNode*)) {
    int i;

    if (node == NULL) {
        return;
    }

    /* 先遍历所有子节点 */
    for (i = 0; i < node->childCount; i++) {
        postOrderTraverse(node->children[i], visit);
    }

    /* 再处理当前节点 */
    if (visit != NULL) {
        visit(node);
    }
}

/* 显示所有主评论及其回复 */
void displayAllComments(CommentSystem* system) {
    int i;

    if (system == NULL) {
        return;
    }
    if (system->rootCount == 0) {
        printf("暂无评论！\n");
        return;
    }

    printf("\n========== 评论列表 ==========\n");
    for (i = 0; i < system->rootCount; i++) {
        printf("\n--- 主评论 %d ---\n", i + 1);
        displayComment(system->rootComments[i], 0);
    }
    printf("\n==============================\n\n");
}

/* ==================== 查找操作 ==================== */

/* 深度优先搜索：根据ID查找评论 */
CommentNode* findCommentById(CommentNode* root, int id) {
    int i;

    if (root == NULL) {
        return NULL;
    }

    /* 如果当前节点匹配，直接返回 */
    if (root->id == id) {
        return root;
    }

    /* 在子树中递归查找 */
    for (i = 0; i < root->childCount; i++) {
        CommentNode* found = findCommentById(root->children[i], id);
        if (found != NULL) {
            return found;
        }
    }

    return NULL;
}

/* 在整个系统中查找评论 */
CommentNode* findCommentInSystem(CommentSystem* system, int id) {
    int i;

    if (system == NULL) {
        return NULL;
    }
    for (i = 0; i < system->rootCount; i++) {
        CommentNode* found = findCommentById(system->rootComments[i], id);
        if (found != NULL) {
            return found;
        }
    }
    return NULL;
}

/* 查找某个作者的所有评论 */
void findCommentsByAuthor(CommentNode* root, const char* author,
                          CommentNode** results, int* count, int maxResults) {
    int i;

    if (root == NULL || author == NULL || results == NULL ||
        count == NULL || maxResults <= 0 || *count >= maxResults) {
        return;
    }

    /* 如果当前节点匹配，添加到结果数组 */
    if (strcmp(root->author, author) == 0) {
        results[*count] = root;
        (*count)++;
    }

    /* 递归查找子树 */
    for (i = 0; i < root->childCount; i++) {
        findCommentsByAuthor(root->children[i], author, results, count, maxResults);
    }
}

/* ==================== 删除操作 ==================== */

/* 从父节点的子节点数组中移除指定节点 */
void removeFromParent(CommentNode* parent, CommentNode* child) {
    int index = -1;
    int i;

    if (parent == NULL || child == NULL) {
        return;
    }

    /* 查找子节点在数组中的位置 */
    for (i = 0; i < parent->childCount; i++) {
        if (parent->children[i] == child) {
            index = i;
            break;
        }
    }

    if (index == -1) {
        printf("未找到子节点！\n");
        return;
    }

    /* 将后面的元素前移 */
    for (i = index; i < parent->childCount - 1; i++) {
        parent->children[i] = parent->children[i + 1];
    }
    parent->children[parent->childCount - 1] = NULL;
    parent->childCount--;
    child->parent = NULL;
}

/* 删除评论及其所有子评论（级联删除） */
void deleteComment(CommentNode* node) {
    if (node == NULL) {
        return;
    }

    /* 先删除所有子评论（后序遍历的顺序） */
    while (node->childCount > 0) {
        deleteComment(node->children[node->childCount - 1]);
    }

    /* 从父节点中移除 */
    if (node->parent != NULL) {
        removeFromParent(node->parent, node);
    }

    /* 释放子节点数组内存 */
    if (node->children != NULL) {
        free(node->children);
    }

    /* 释放节点本身 */
    free(node);
}

/* 从系统中删除指定ID的评论 */
int deleteCommentFromSystem(CommentSystem* system, int id) {
    CommentNode* target;
    int i, j;

    if (system == NULL) {
        return 0;
    }

    /* 查找评论 */
    target = findCommentInSystem(system, id);
    if (target == NULL) {
        printf("未找到ID为 %d 的评论！\n", id);
        return 0;
    }

    /* 如果是主评论，从系统中移除 */
    if (target->parent == NULL) {
        for (i = 0; i < system->rootCount; i++) {
            if (system->rootComments[i] == target) {
                for (j = i; j < system->rootCount - 1; j++) {
                    system->rootComments[j] = system->rootComments[j + 1];
                }
                system->rootCount--;
                system->rootComments[system->rootCount] = NULL;
                break;
            }
        }
    }

    /* 删除评论及其所有子评论 */
    deleteComment(target);

    printf("评论 %d 及其所有回复已删除！\n", id);
    return 1;
}

/* ==================== 统计和辅助功能 ==================== */

/* 统计某个评论及其所有子评论的总数 */
int countAllComments(CommentNode* root) {
    int count = 1;
    int i;

    if (root == NULL) {
        return 0;
    }

    /* 递归统计所有子节点 */
    for (i = 0; i < root->childCount; i++) {
        count += countAllComments(root->children[i]);
    }
    return count;
}

/* 统计系统中的总评论数 */
int countTotalComments(CommentSystem* system) {
    int total = 0;
    int i;

    if (system == NULL) {
        return 0;
    }
    for (i = 0; i < system->rootCount; i++) {
        total += countAllComments(system->rootComments[i]);
    }
    return total;
}

/* 计算树的最大深度 */
int getTreeDepth(CommentNode* root) {
    int maxChildDepth = 0;
    int i;

    if (root == NULL) {
        return 0;
    }
    if (root->childCount == 0) {
        return 1;
    }

    for (i = 0; i < root->childCount; i++) {
        int childDepth = getTreeDepth(root->children[i]);
        if (childDepth > maxChildDepth) {
            maxChildDepth = childDepth;
        }
    }
    return 1 + maxChildDepth;
}

/* 给评论点赞 */
void likeComment(CommentNode* comment) {
    if (comment == NULL) {
        printf("评论不存在！\n");
        return;
    }

    comment->likeCount++;
    printf("评论 %d 点赞成功！当前点赞数：%d\n", comment->id, comment->likeCount);
}

/* 输入评论信息，成功返回1，遇到输入结束（EOF）返回0 */
int inputCommentInfo(char* content, char* author) {
    while (1) {
        printf("请输入评论内容：");
        if (!readLine(content, MAX_CONTENT_LEN)) {
            return 0;
        }
        if (content[0] != '\0') {
            break;
        }
        printf("评论内容不能为空，请重新输入。\n");
    }

    while (1) {
        printf("请输入作者名称：");
        if (!readLine(author, MAX_AUTHOR_LEN)) {
            return 0;
        }
        if (author[0] != '\0') {
            break;
        }
        printf("作者名称不能为空，请重新输入。\n");
    }

    return 1;
}

/* ==================== 菜单系统 ==================== */

/* 主菜单 */
void showMainMenu(void) {
    printf("\n========== 评论系统 ==========\n");
    printf("1. 添加主评论\n");
    printf("2. 添加回复\n");
    printf("3. 显示所有评论\n");
    printf("4. 查找评论\n");
    printf("5. 删除评论\n");
    printf("6. 点赞评论\n");
    printf("7. 统计信息\n");
    printf("8. 按点赞数排序\n");
    printf("9. 按时间排序\n");
    printf("10. 保存到文件\n");
    printf("11. 从文件加载\n");
    printf("12. 树形图显示\n");
    printf("0. 退出程序\n");
    printf("================================\n");
    printf("请选择操作：");
}

/* 查找子菜单 */
void showSearchMenu(void) {
    printf("\n========== 查找评论 ==========\n");
    printf("1. 根据ID查找\n");
    printf("2. 根据作者查找\n");
    printf("0. 返回主菜单\n");
    printf("================================\n");
    printf("请选择操作：");
}

/* ==================== 内存清理 ==================== */

/* 后序遍历时使用的访问函数：释放节点及其子节点数组 */
static void freeCommentNode(CommentNode* node) {
    if (node == NULL) {
        return;
    }
    free(node->children);
    free(node);
}

/* 释放整个评论系统 */
void destroyCommentSystem(CommentSystem* system) {
    int i;

    if (system == NULL) {
        return;
    }
    for (i = 0; i < system->rootCount; i++) {
        postOrderTraverse(system->rootComments[i], freeCommentNode);
    }
    free(system->rootComments);
    system->rootComments = NULL;
    system->rootCount = 0;
    system->rootCapacity = 0;
}

/* ==================== 扩展功能：排序 ==================== */

/* 比较函数的约定：返回1表示 a 应排在 b 的前面；相等时返回0（保持原有先后） */
typedef int (*CommentCompareFunc)(const CommentNode*, const CommentNode*);

static int compareByLikes(const CommentNode* a, const CommentNode* b) {
    return a->likeCount > b->likeCount;
}

static int compareByTime(const CommentNode* a, const CommentNode* b) {
    return a->timestamp > b->timestamp;
}

/* 稳定的插入排序；元素较少，这里直接对指针数组排序 */
static void insertionSortComments(CommentNode** items, int count, CommentCompareFunc before) {
    int i;

    for (i = 1; i < count; i++) {
        CommentNode* key = items[i];
        int j = i - 1;
        while (j >= 0 && before(key, items[j])) {
            items[j + 1] = items[j];
            j--;
        }
        items[j + 1] = key;
    }
}

/* 递归地对每个节点的子节点数组排序 */
static void sortChildrenRecursive(CommentNode* node, CommentCompareFunc before) {
    int i;

    if (node == NULL) {
        return;
    }
    insertionSortComments(node->children, node->childCount, before);
    for (i = 0; i < node->childCount; i++) {
        sortChildrenRecursive(node->children[i], before);
    }
}

static void sortSystemComments(CommentSystem* system, CommentCompareFunc before) {
    int i;

    insertionSortComments(system->rootComments, system->rootCount, before);
    for (i = 0; i < system->rootCount; i++) {
        sortChildrenRecursive(system->rootComments[i], before);
    }
}

/* 按点赞数从高到低排序（主评论和每层回复分别排序） */
void sortCommentsByLikes(CommentSystem* system) {
    if (system == NULL || system->rootCount == 0) {
        printf("暂无评论，无需排序。\n");
        return;
    }
    sortSystemComments(system, compareByLikes);
    printf("已按点赞数从高到低排序（主评论及每层回复分别排序）。\n");
}

/* 按时间从新到旧排序（主评论和每层回复分别排序） */
void sortCommentsByTime(CommentSystem* system) {
    if (system == NULL || system->rootCount == 0) {
        printf("暂无评论，无需排序。\n");
        return;
    }
    sortSystemComments(system, compareByTime);
    printf("已按时间从新到旧排序（主评论及每层回复分别排序）。\n");
}

/* ==================== 扩展功能：树形图可视化 ==================== */

/* prefix 为当前子树前缀，isLast 表示该节点是否是父节点的最后一个子节点 */
static void displayVisualSubtree(CommentNode* node, const char* prefix, int isLast) {
    char childPrefix[1024];
    int i;

    if (node == NULL) {
        return;
    }

    printf("%s%s[%s] %s (ID: %d, 点赞: %d)\n",
           prefix,
           isLast ? "└── " : "├── ",
           node->author,
           node->content,
           node->id,
           node->likeCount);

    snprintf(childPrefix, sizeof(childPrefix), "%s%s",
             prefix, isLast ? "    " : "│   ");

    for (i = 0; i < node->childCount; i++) {
        displayVisualSubtree(node->children[i], childPrefix, i == node->childCount - 1);
    }
}

/* 使用树形连接符显示整个评论森林，更直观地展示层级关系 */
void displayCommentVisualTree(CommentSystem* system) {
    int i, j;

    if (system == NULL) {
        return;
    }
    if (system->rootCount == 0) {
        printf("暂无评论！\n");
        return;
    }

    printf("\n========== 评论树（可视化） ==========\n");
    for (i = 0; i < system->rootCount; i++) {
        CommentNode* root = system->rootComments[i];
        printf("\n● [%s] %s (ID: %d, 点赞: %d)\n",
               root->author, root->content, root->id, root->likeCount);
        for (j = 0; j < root->childCount; j++) {
            displayVisualSubtree(root->children[j], "", j == root->childCount - 1);
        }
    }
    printf("\n======================================\n\n");
}

/* ==================== 扩展功能：保存与加载 ==================== */

/* 从文件读取一行并去掉行尾换行符；适合读取元数据行 */
static int readLineFromFile(FILE* fp, char* buffer, size_t size) {
    size_t len;

    if (fp == NULL || buffer == NULL || size == 0) {
        return 0;
    }
    if (fgets(buffer, (int)size, fp) == NULL) {
        return 0;
    }
    len = strlen(buffer);
    if (len > 0 && buffer[len - 1] == '\n') {
        buffer[--len] = '\0';
    }
    if (len > 0 && buffer[len - 1] == '\r') {
        buffer[--len] = '\0';
    }
    return 1;
}

/* 读取作者/内容后，消耗记录结尾的换行符（兼容 CRLF） */
static int consumeRecordNewline(FILE* fp) {
    int ch = fgetc(fp);
    if (ch == '\r') {
        ch = fgetc(fp);
    }
    return ch == '\n';
}

/*
 * 保存格式（文本，COMMENT_SYSTEM_V1）：
 *   COMMENT_SYSTEM_V1
 *   NEXT_ID <int>
 *   ROOT_COUNT <int>
 *   NODE
 *   <id> <timestamp> <likeCount> <authorLen> <contentLen> <childCount>
 *   <author 的 authorLen 个字节> + 换行
 *   <content 的 contentLen 个字节> + 换行
 *   ...（按先序遍历重复 NODE 记录）
 *   END
 * 字符串使用长度前缀存储，因此可以安全保存含空格、标点等字符的评论。
 */
static int writeCommentNodeToFile(FILE* fp, CommentNode* node) {
    int i;
    int authorLen = (int)strlen(node->author);
    int contentLen = (int)strlen(node->content);

    if (fprintf(fp, "NODE\n%d %lld %d %d %d %d\n",
                node->id, (long long)node->timestamp, node->likeCount,
                authorLen, contentLen, node->childCount) < 0) {
        return 0;
    }
    if (authorLen > 0 &&
        fwrite(node->author, 1, (size_t)authorLen, fp) != (size_t)authorLen) {
        return 0;
    }
    if (fputc('\n', fp) == EOF) {
        return 0;
    }
    if (contentLen > 0 &&
        fwrite(node->content, 1, (size_t)contentLen, fp) != (size_t)contentLen) {
        return 0;
    }
    if (fputc('\n', fp) == EOF) {
        return 0;
    }

    for (i = 0; i < node->childCount; i++) {
        if (!writeCommentNodeToFile(fp, node->children[i])) {
            return 0;
        }
    }
    return 1;
}

/* 保存评论系统到文件；成功返回1，失败返回0 */
int saveCommentSystem(CommentSystem* system, const char* filename) {
    FILE* fp;
    int i;
    int ok = 1;

    if (system == NULL || filename == NULL) {
        return 0;
    }
    fp = fopen(filename, "wb");
    if (fp == NULL) {
        printf("无法打开文件 \"%s\" 进行保存！\n", filename);
        return 0;
    }

    if (fprintf(fp, "COMMENT_SYSTEM_V1\nNEXT_ID %d\nROOT_COUNT %d\n",
                system->nextId, system->rootCount) < 0) {
        ok = 0;
    }
    for (i = 0; ok && i < system->rootCount; i++) {
        if (!writeCommentNodeToFile(fp, system->rootComments[i])) {
            ok = 0;
        }
    }
    if (ok && fprintf(fp, "END\n") < 0) {
        ok = 0;
    }
    if (fclose(fp) != 0) {
        ok = 0;
    }

    if (!ok) {
        printf("保存文件时发生错误！\n");
        return 0;
    }
    printf("已保存 %d 条评论到文件 \"%s\"。\n", countTotalComments(system), filename);
    return 1;
}

/* 读取失败时释放已经建立的局部子树（不处理父节点关系） */
static void freeSubtreeBare(CommentNode* node) {
    int i;

    if (node == NULL) {
        return;
    }
    for (i = 0; i < node->childCount; i++) {
        freeSubtreeBare(node->children[i]);
    }
    free(node->children);
    free(node);
}

/* 从文件递归读取一个节点及其所有子节点；读取失败返回NULL */
static CommentNode* readCommentNodeFromFile(FILE* fp, CommentNode* parent,
                                             int depth, int* nodeCount) {
    char line[512];
    int id, likeCount, authorLen, contentLen, childCount, i;
    long long timestamp;
    CommentNode* node;

    if (!readLineFromFile(fp, line, sizeof(line)) || strcmp(line, "NODE") != 0) {
        return NULL;
    }
    if (!readLineFromFile(fp, line, sizeof(line))) {
        return NULL;
    }
    if (sscanf(line, "%d %lld %d %d %d %d",
               &id, &timestamp, &likeCount,
               &authorLen, &contentLen, &childCount) != 6) {
        return NULL;
    }
    if (id <= 0 || likeCount < 0 || depth > MAX_DEPTH ||
        authorLen < 0 || authorLen >= MAX_AUTHOR_LEN ||
        contentLen < 0 || contentLen >= MAX_CONTENT_LEN ||
        childCount < 0 || childCount > MAX_LOAD_NODES ||
        *nodeCount >= MAX_LOAD_NODES) {
        return NULL;
    }

    (*nodeCount)++;
    node = createCommentNode(id, "", "");
    if (node == NULL) {
        return NULL;
    }
    node->timestamp = (time_t)timestamp;
    node->likeCount = likeCount;
    node->parent = parent;
    node->depth = depth;

    if (authorLen > 0 &&
        fread(node->author, 1, (size_t)authorLen, fp) != (size_t)authorLen) {
        freeSubtreeBare(node);
        return NULL;
    }
    node->author[authorLen] = '\0';
    if (!consumeRecordNewline(fp)) {
        freeSubtreeBare(node);
        return NULL;
    }

    if (contentLen > 0 &&
        fread(node->content, 1, (size_t)contentLen, fp) != (size_t)contentLen) {
        freeSubtreeBare(node);
        return NULL;
    }
    node->content[contentLen] = '\0';
    if (!consumeRecordNewline(fp)) {
        freeSubtreeBare(node);
        return NULL;
    }

    if (childCount > 0) {
        node->children = (CommentNode**)malloc((size_t)childCount * sizeof(CommentNode*));
        if (node->children == NULL) {
            freeSubtreeBare(node);
            return NULL;
        }
        node->childCapacity = childCount;
        for (i = 0; i < childCount; i++) {
            CommentNode* child = readCommentNodeFromFile(fp, node, depth + 1, nodeCount);
            if (child == NULL) {
                freeSubtreeBare(node);
                return NULL;
            }
            node->children[node->childCount++] = child;
        }
    }
    return node;
}

/* 从文件加载评论系统：成功时替换当前数据并返回1；失败不破坏当前数据，返回0 */
int loadCommentSystem(CommentSystem* system, const char* filename) {
    FILE* fp;
    char line[512];
    int nextId = 0, rootCount = 0, i, nodeCount = 0;
    CommentSystem temp;

    if (system == NULL || filename == NULL) {
        return 0;
    }
    fp = fopen(filename, "rb");
    if (fp == NULL) {
        printf("无法打开文件 \"%s\"！\n", filename);
        return 0;
    }

    if (!readLineFromFile(fp, line, sizeof(line)) ||
        strcmp(line, "COMMENT_SYSTEM_V1") != 0) {
        goto fail;
    }
    if (!readLineFromFile(fp, line, sizeof(line)) ||
        sscanf(line, "NEXT_ID %d", &nextId) != 1) {
        goto fail;
    }
    if (!readLineFromFile(fp, line, sizeof(line)) ||
        sscanf(line, "ROOT_COUNT %d", &rootCount) != 1) {
        goto fail;
    }
    if (nextId < 1 || rootCount < 0 || rootCount > MAX_LOAD_NODES) {
        goto fail;
    }

    initCommentSystem(&temp);
    temp.nextId = nextId;

    if (rootCount > 0) {
        temp.rootComments = (CommentNode**)malloc((size_t)rootCount * sizeof(CommentNode*));
        if (temp.rootComments == NULL) {
            goto fail_temp;
        }
        temp.rootCapacity = rootCount;
        for (i = 0; i < rootCount; i++) {
            CommentNode* root = readCommentNodeFromFile(fp, NULL, 0, &nodeCount);
            if (root == NULL) {
                goto fail_temp;
            }
            temp.rootComments[temp.rootCount++] = root;
        }
    }

    if (!readLineFromFile(fp, line, sizeof(line)) || strcmp(line, "END") != 0) {
        goto fail_temp;
    }
    fclose(fp);
    fp = NULL;

    destroyCommentSystem(system);
    *system = temp;
    printf("已从文件 \"%s\" 加载 %d 条主评论，共 %d 条评论。\n",
           filename, system->rootCount, countTotalComments(system));
    return 1;

fail_temp:
    destroyCommentSystem(&temp);
fail:
    if (fp != NULL) {
        fclose(fp);
    }
    printf("加载失败：文件不存在或格式不正确！\n");
    return 0;
}


/* ==================== 主程序 ==================== */

int main(void) {
    CommentSystem system;
    int choice = 0;
    int subChoice = 0;
    int commentId = 0;
    int parentId = 0;
    char content[MAX_CONTENT_LEN];
    char author[MAX_AUTHOR_LEN];

    initCommentSystem(&system);
    printf("欢迎使用评论系统！\n");

    while (1) {
        showMainMenu();
        if (!readInt(&choice)) {
            printf("\n输入结束，程序退出。\n");
            break;
        }

        switch (choice) {
        case 1: { /* 添加主评论 */
            CommentNode* newComment;
            if (!inputCommentInfo(content, author)) {
                printf("\n输入结束，程序退出。\n");
                goto cleanup;
            }
            newComment = createCommentNode(system.nextId, content, author);
            if (newComment != NULL) {
                if (addRootComment(&system, newComment)) {
                    system.nextId++;
                } else {
                    deleteComment(newComment);
                }
            }
            break;
        }

        case 2: { /* 添加回复 */
            CommentNode* parent;
            CommentNode* newReply;

            printf("请输入父评论ID：");
            if (!readInt(&parentId)) {
                printf("\n输入结束，程序退出。\n");
                goto cleanup;
            }

            parent = findCommentInSystem(&system, parentId);
            if (parent == NULL) {
                printf("未找到ID为 %d 的评论！\n", parentId);
                break;
            }

            if (!inputCommentInfo(content, author)) {
                printf("\n输入结束，程序退出。\n");
                goto cleanup;
            }
            newReply = createCommentNode(system.nextId, content, author);
            if (newReply != NULL) {
                if (addReply(parent, newReply)) {
                    system.nextId++;
                } else {
                    deleteComment(newReply);
                }
            }
            break;
        }

        case 3: /* 显示所有评论 */
            displayAllComments(&system);
            break;

        case 4: /* 查找评论 */
            while (1) {
                showSearchMenu();
                if (!readInt(&subChoice)) {
                    printf("\n输入结束，程序退出。\n");
                    goto cleanup;
                }

                if (subChoice == 0) {
                    break;
                }

                switch (subChoice) {
                case 1: { /* 根据ID查找 */
                    CommentNode* found;
                    printf("请输入评论ID：");
                    if (!readInt(&commentId)) {
                        printf("\n输入结束，程序退出。\n");
                        goto cleanup;
                    }
                    found = findCommentInSystem(&system, commentId);
                    if (found != NULL) {
                        printf("\n找到评论：\n");
                        displayComment(found, 0);
                    } else {
                        printf("未找到ID为 %d 的评论！\n", commentId);
                    }
                    break;
                }

                case 2: { /* 根据作者查找 */
                    int totalFound = 0;
                    int i;

                    printf("请输入作者名称：");
                    if (!readLine(author, sizeof(author))) {
                        printf("\n输入结束，程序退出。\n");
                        goto cleanup;
                    }

                    printf("\n%s 的所有评论：\n", author);
                    for (i = 0; i < system.rootCount; i++) {
                        CommentNode* results[100];
                        int count = 0;
                        int j;

                        findCommentsByAuthor(
                            system.rootComments[i],
                            author,
                            results,
                            &count,
                            100
                        );

                        for (j = 0; j < count; j++) {
                            displayComment(results[j], 0);
                            printf("\n");
                        }
                        totalFound += count;
                    }
                    if (totalFound == 0) {
                        printf("未找到作者 \"%s\" 的评论！\n", author);
                    }
                    break;
                }

                default:
                    printf("无效的选择，请重新输入！\n");
                    break;
                }
            }
            break;

        case 5: /* 删除评论 */
            printf("请输入要删除的评论ID：");
            if (!readInt(&commentId)) {
                printf("\n输入结束，程序退出。\n");
                goto cleanup;
            }
            deleteCommentFromSystem(&system, commentId);
            break;

        case 6: { /* 点赞评论 */
            CommentNode* target;
            printf("请输入要点赞的评论ID：");
            if (!readInt(&commentId)) {
                printf("\n输入结束，程序退出。\n");
                goto cleanup;
            }
            target = findCommentInSystem(&system, commentId);
            if (target != NULL) {
                likeComment(target);
            } else {
                printf("未找到ID为 %d 的评论！\n", commentId);
            }
            break;
        }

        case 7: { /* 统计信息 */
            int totalComments = countTotalComments(&system);
            int maxTreeDepth = 0;
            int i;

            for (i = 0; i < system.rootCount; i++) {
                int depth = getTreeDepth(system.rootComments[i]);
                if (depth > maxTreeDepth) {
                    maxTreeDepth = depth;
                }
            }

            printf("\n========== 统计信息 ==========\n");
            printf("主评论数量：%d\n", system.rootCount);
            printf("总评论数量：%d\n", totalComments);
            if (system.rootCount > 0) {
                printf("平均每主评论回复数：%.2f\n",
                       (float)(totalComments - system.rootCount) / system.rootCount);
            }
            printf("评论树最大层数：%d\n", maxTreeDepth);
            printf("==============================\n\n");
            break;
        }

        case 8: /* 按点赞数排序 */
            sortCommentsByLikes(&system);
            break;

        case 9: /* 按时间排序 */
            sortCommentsByTime(&system);
            break;

        case 10: { /* 保存到文件 */
            char filename[512];
            printf("请输入保存文件名（直接回车使用 %s）：", DEFAULT_DATA_FILE);
            if (!readLine(filename, sizeof(filename))) {
                printf("\n输入结束，程序退出。\n");
                goto cleanup;
            }
            if (filename[0] == '\0') {
                strcpy(filename, DEFAULT_DATA_FILE);
            }
            saveCommentSystem(&system, filename);
            break;
        }

        case 11: { /* 从文件加载 */
            char filename[512];
            printf("注意：从文件加载会替换当前所有评论。\n");
            printf("请输入要加载的文件名（直接回车使用 %s）：", DEFAULT_DATA_FILE);
            if (!readLine(filename, sizeof(filename))) {
                printf("\n输入结束，程序退出。\n");
                goto cleanup;
            }
            if (filename[0] == '\0') {
                strcpy(filename, DEFAULT_DATA_FILE);
            }
            loadCommentSystem(&system, filename);
            break;
        }

        case 12: /* 树形图可视化显示 */
            displayCommentVisualTree(&system);
            break;

        case 0: /* 退出程序 */
            printf("感谢使用，再见！\n");
            goto cleanup;

        default:
            printf("无效的选择，请重新输入！\n");
            break;
        }
    }

cleanup:
    destroyCommentSystem(&system);
    return 0;
}
