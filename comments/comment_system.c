/*
 * 数据结构课程作业：模拟抖音评论系统实现
 *
 * 使用多叉树（N-ary Tree）实现评论的嵌套显示、添加回复、查找、删除、点赞和统计。
 * 主评论构成森林，每条主评论及其所有回复构成一棵多叉树。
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
    printf("请输入评论内容：");
    if (!readLine(content, MAX_CONTENT_LEN)) {
        return 0;
    }

    printf("请输入作者名称：");
    if (!readLine(author, MAX_AUTHOR_LEN)) {
        return 0;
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
