"""把 notes/*.txt 切成文本块，输出给 C++ 主程序使用的 chunks.txt。

只使用 Python 标准库，现在就能跑，不需要装任何东西。
用法：python python/prepare_notes.py
"""

from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
NOTES_DIR = ROOT / "notes"
OUTPUT = NOTES_DIR / "chunks.txt"
MAX_CHARS = 150


def load_notes():
    texts = []
    # 这些是程序自己生成的辅助文件，不是课程笔记，要排除掉
    skip = {"chunks.txt", "question.txt", "_prompt.txt"}
    for path in sorted(NOTES_DIR.glob("*.txt")):
        if path.name in skip:
            continue
        texts.append(path.read_text(encoding="utf-8"))
    return texts


def split_chunks(text, max_chars=MAX_CHARS):
    paragraphs = [p.strip() for p in text.split("\n") if p.strip()]
    chunks, current = [], ""
    for para in paragraphs:
        if len(current) + len(para) > max_chars and current:
            chunks.append(current)
            current = para
        else:
            current = (current + " " + para).strip()
    if current:
        chunks.append(current)
    return chunks


def main():
    all_chunks = []
    for text in load_notes():
        all_chunks.extend(split_chunks(text))
    OUTPUT.write_text("\n".join(all_chunks), encoding="utf-8")
    print(f"已生成 {len(all_chunks)} 个文本块 -> {OUTPUT}")
    for i, chunk in enumerate(all_chunks, 1):
        print(f"  [{i}] {chunk[:60]}...")


if __name__ == "__main__":
    main()
