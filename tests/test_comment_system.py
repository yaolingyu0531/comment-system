#!/usr/bin/env python3
"""Automated tests for comment_system.c (Python standard library only).

Usage:  python tests/test_comment_system.py

The tests build the C program with gcc/clang (or the compiler named by the
CC environment variable), then drive the program through stdin/stdout.
"""

from pathlib import Path
import os
import shutil
import subprocess
import sys
import tempfile


ROOT = Path(__file__).resolve().parent.parent
SOURCE = ROOT / "comments" / "comment_system.c"


def check(condition, message):
    if not condition:
        raise AssertionError(message)


def compile_program(workdir):
    compiler = os.environ.get("CC") or shutil.which("gcc") or shutil.which("clang") or shutil.which("cc")
    if not compiler:
        raise RuntimeError("未找到 C 编译器，请安装 gcc，或设置 CC 环境变量。")

    exe = workdir / ("comment_system.exe" if os.name == "nt" else "comment_system")
    command = [
        compiler,
        "-std=c11",
        "-Wall",
        "-Wextra",
        "-Wpedantic",
        "-O2",
        str(SOURCE),
        "-o",
        str(exe),
    ]
    completed = subprocess.run(
        command,
        cwd=str(workdir),
        capture_output=True,
        text=True,
        encoding="utf-8",
        errors="replace",
        timeout=120,
    )
    check(completed.returncode == 0, "编译失败:\n" + completed.stderr)
    return exe


def run_program(exe, lines, workdir):
    if isinstance(lines, str):
        input_text = lines
    else:
        input_text = "\n".join(lines) + "\n"

    completed = subprocess.run(
        [str(exe)],
        input=input_text,
        cwd=str(workdir),
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
        encoding="utf-8",
        errors="replace",
        timeout=20,
    )
    check(completed.returncode == 0, "程序退出状态异常: %s\n%s" % (completed.returncode, completed.stderr))
    return completed.stdout.replace("\r\n", "\n")


def test_core(exe, workdir):
    lines = [
        "3", "7",
        "1", "", "有效评论", "", "作者A",
        "1", "第二条", "作者B",
        "2", "1", "回复一", "作者B",
        "6", "1",
        "3", "7",
        "4", "1", "1", "4", "1", "999", "0",
        "4", "2", "作者B", "0",
        "0",
    ]
    out = run_program(exe, lines, workdir)

    check("暂无评论！" in out, "空系统显示失败")
    check("总评论数量：0" in out, "空系统统计失败")
    check(out.count("主评论添加成功！") == 2, "主评论添加次数不正确")
    check(out.count("回复添加成功！") == 1, "回复添加次数不正确")
    check("评论内容不能为空，请重新输入。" in out, "空评论内容没有被拒绝")
    check("作者名称不能为空，请重新输入。" in out, "空作者名称没有被拒绝")
    check("评论 1 点赞成功！当前点赞数：1" in out, "点赞失败")
    check("总评论数量：3" in out, "总评论数量不正确")
    check("平均每主评论回复数：0.50" in out, "平均回复数不正确")
    check("评论树最大层数：2" in out, "树深度不正确")
    check("  [作者B] 回复一" in out, "树形缩进显示不正确")
    check("找到评论：" in out, "按ID查找失败")
    check("未找到ID为 999 的评论！" in out, "不存在的ID没有被报告")
    check("作者B 的所有评论：" in out, "按作者查找失败")
    check("无效的选择，请重新输入！" in out, "无效子菜单处理失败")
    check("感谢使用，再见！" in out, "正常退出提示缺失")


def test_depth_limit(exe, workdir):
    lines = [
        "1", "根评论", "作者",
        "2", "1", "一层", "A",
        "2", "2", "二层", "B",
        "2", "3", "三层", "C",
        "2", "4", "四层", "D",
        "7", "3", "0",
    ]
    out = run_program(exe, lines, workdir)

    check(out.count("回复添加成功！") == 3, "最大深度内应允许三层回复")
    check("超过最大嵌套深度（3层）！无法添加回复。" in out, "超过最大深度没有被拒绝")
    check("总评论数量：4" in out, "深度拒绝后评论数量不正确")
    check("评论树最大层数：4" in out, "最大层数不正确")
    check("[D] 四层" not in out, "被拒绝的回复不应出现在树中")
    check("      [C] 三层" in out, "三层回复的缩进不正确")


def test_delete_like_stats(exe, workdir):
    lines = [
        "1", "待删除", "甲",
        "1", "保留", "乙",
        "2", "1", "删除我的一层", "丙",
        "2", "3", "删除我的二层", "丁",
        "2", "1", "保留的回复", "戊",
        "6", "1", "6", "4",
        "7", "3",
        "5", "3", "7", "3",
        "5", "1", "7",
        "5", "99", "3", "7", "0",
    ]
    out = run_program(exe, lines, workdir)

    check("评论 1 点赞成功！当前点赞数：1" in out, "点赞失败")
    check("评论 4 点赞成功！当前点赞数：1" in out, "子评论点赞失败")
    check("总评论数量：5" in out, "删除前总评论数不正确")
    check("平均每主评论回复数：1.50" in out, "删除前平均回复数不正确")
    check("评论 3 及其所有回复已删除！" in out, "级联删除提示缺失")
    check("总评论数量：3" in out, "级联删除后的评论数不正确")
    check("评论 1 及其所有回复已删除！" in out, "主评论删除提示缺失")
    check("总评论数量：1" in out, "删除主评论后的评论数不正确")
    check("未找到ID为 99 的评论！" in out, "删除不存在的ID处理失败")

    marker = "========== 评论列表 =========="
    last_display = out[out.rfind(marker):]
    check("保留的回复" not in last_display, "级联删除后仍显示已删除的子评论")
    check("[乙] 保留" in last_display, "最终剩余的评论不正确")


def _sort_fixture(path):
    """Create a fixture with timestamps and like counts that differ."""

    def node(node_id, timestamp, likes, author, content, children):
        return {
            "id": node_id,
            "ts": timestamp,
            "likes": likes,
            "author": author,
            "content": content,
            "children": children,
        }

    roots = [
        node(1, 1000, 0, "甲", "A-old", [
            node(4, 2000, 9, "丁", "A-old-reply", [
                node(7, 6000, 0, "庚", "A-old-child", []),
            ]),
            node(5, 5000, 1, "戊", "A-new-reply", []),
        ]),
        node(2, 3000, 5, "乙", "B-newer", []),
        node(3, 2000, 3, "丙", "C-middle", [
            node(6, 4000, 0, "己", "C-reply", []),
        ]),
    ]

    lines = ["COMMENT_SYSTEM_V1", "NEXT_ID 8", "ROOT_COUNT 3"]

    def add_node(item):
        lines.append("NODE")
        lines.append(
            "%d %d %d %d %d %d"
            % (
                item["id"],
                item["ts"],
                item["likes"],
                len(item["author"].encode("utf-8")),
                len(item["content"].encode("utf-8")),
                len(item["children"]),
            )
        )
        lines.append(item["author"])
        lines.append(item["content"])
        for child in item["children"]:
            add_node(child)

    for item in roots:
        add_node(item)
    lines.append("END")
    path.write_text("\n".join(lines) + "\n", encoding="utf-8")


def test_sort_and_visual(exe, workdir):
    fixture = workdir / "sort_data.txt"
    _sort_fixture(fixture)

    out = run_program(exe, ["11", "sort_data.txt", "9", "3", "8", "3", "12", "0"], workdir)
    check("已从文件 \"sort_data.txt\" 加载 3 条主评论，共 7 条评论。" in out, "排序测试数据加载失败")

    blocks = out.split("========== 评论列表 ==========")[1:]
    check(len(blocks) == 2, "排序测试应显示两次评论列表")
    time_view = blocks[0].split("========== 评论系统 ==========")[0]
    like_view = blocks[1].split("========== 评论系统 ==========")[0]

    check(time_view.index("B-newer") < time_view.index("C-middle") < time_view.index("A-old"),
          "按时间排序的主评论顺序不正确")
    check(time_view.index("A-new-reply") < time_view.index("A-old-reply"),
          "按时间排序的子回复顺序不正确")
    check(like_view.index("A-old-reply") < like_view.index("A-new-reply"),
          "按点赞数排序的子回复顺序不正确")

    check("已按时间从新到旧排序" in out, "时间排序提示缺失")
    check("已按点赞数从高到低排序" in out, "点赞排序提示缺失")
    check("评论树（可视化）" in out, "树形图显示缺失")
    check("├── " in out and "└── " in out and "│   " in out, "树形连接符缺失")


def test_save_load(exe, workdir):
    data = workdir / "comments_data.txt"
    if data.exists():
        data.unlink()

    out = run_program(exe, [
        "1", "可保存评论", "作者甲",
        "2", "1", "可保存回复", "作者乙",
        "6", "2",
        "10", "",
        "0",
    ], workdir)
    check(data.exists(), "默认保存文件不存在")
    check("已保存 2 条评论到文件 \"comments_data.txt\"。" in out, "保存提示缺失")
    check(data.read_text(encoding="utf-8").startswith("COMMENT_SYSTEM_V1\n"), "保存文件头不正确")

    bad = workdir / "bad_format.txt"
    bad.write_text("not a data file\n", encoding="utf-8")

    out2 = run_program(exe, ["11", "", "11", "bad_format.txt", "3", "7", "0"], workdir)
    check("已从文件 \"comments_data.txt\" 加载 1 条主评论，共 2 条评论。" in out2, "加载提示不正确")
    check("加载失败：文件不存在或格式不正确！" in out2, "坏文件应该加载失败")
    check("[作者乙] 可保存回复 (点赞: 1, ID: 2)" in out2, "加载后回复/点赞数据丢失")
    check("总评论数量：2" in out2, "坏文件加载后原数据被破坏")
    check("感谢使用，再见！" in out2, "退出提示缺失")


def test_invalid_input_and_eof(exe, workdir):
    out = run_program(exe, ["abc", "99", "0"], workdir)
    check("无效的输入，请输入数字：" in out, "非数字菜单输入处理失败")
    check("无效的选择，请重新输入！" in out, "非法菜单编号处理失败")

    out = run_program(exe, "", workdir)
    check("输入结束，程序退出。" in out, "EOF 处理失败")

    out = run_program(exe, "1\nonly-content\n", workdir)
    check("输入结束，程序退出。" in out, "添加评论过程中遇到 EOF 的处理失败")


def main():
    if not SOURCE.exists():
        print("找不到源文件: %s" % SOURCE)
        return 1

    with tempfile.TemporaryDirectory(prefix="comment_system_tests_") as temp_dir:
        workdir = Path(temp_dir)
        exe = compile_program(workdir)
        tests = [
            test_core,
            test_depth_limit,
            test_delete_like_stats,
            test_sort_and_visual,
            test_save_load,
            test_invalid_input_and_eof,
        ]
        for test in tests:
            test(exe, workdir)
            print("PASS %s" % test.__name__)

    print("All comment_system tests passed.")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except AssertionError as error:
        print("FAIL: %s" % error)
        sys.exit(1)
