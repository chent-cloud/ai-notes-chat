# 本地 AI 笔记问答器

两周计划的第一个作品。C++ 负责检索和推理调用，Python 负责笔记预处理，模型跑在本地不联网。

**能做什么**：给它一本课程笔记，问它笔记里的问题，它只根据笔记内容回答（笔记里没有就说不知道）。比如问"什么是量化"，它会从笔记里找出量化那段，交给本地大模型生成中文回答。

## 项目结构

```
ai-notes-chat/
├── src/main.cpp              # C++ 主程序：检索笔记 + 拼 prompt + 调用模型
├── python/prepare_notes.py   # Python 预处理：把笔记切成文本块
├── notes/sample_notes.txt    # 示例笔记（换成你自己的课程笔记即可）
├── notes/question.txt        # 问题文件（改这里来换问题，保持 UTF-8）
├── models/                   # 放 GGUF 模型文件（约 470MB，不进 git）
├── CMakeLists.txt
└── .vscode/                  # VS Code 任务与调试配置
```

依赖的外部程序：编译好的 `llama.cpp`（在 `E:\llama.cpp`），提供 `llama-cli.exe`。

## 完整运行流程（Windows + VS 2022）

以下命令都在 **VS Code 的 PowerShell 集成终端**里运行，先 `cd` 到项目目录：

```
cd "E:\workbuddy默认的文件放置，真人\2026-11-29-21-25-05\ai-notes-chat"
```

### 第一步：生成笔记块（不需要模型）

```
python python/prepare_notes.py
```

输出 `notes/chunks.txt`，每行一个文本块。把 `notes/sample_notes.txt` 换成你自己的笔记再跑一次即可。注意 `MAX_CHARS` 控制块大小——设太大（如 500）会把多个主题挤成一块，导致检索时答非所问；设 150 左右能让每段独立成块。

### 第二步：编译

```
& "C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" -S . -B build -G "Visual Studio 17 2022" -A x64
& "C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" --build build --config Release
```

看到 `Build succeeded` 即可。**改了 `src/main.cpp` 后必须重新编译**——否则跑的还是旧的 exe，改动不生效（踩过这个坑）。

CMake 和编译器都用 VS 2022 自带版本，不需要额外安装。但要在原生 PowerShell 里跑，Git Bash 下 CMake 探测不到编译器。

### 第三步：先不接模型，验证逻辑

```
.\build\Release\ai_notes_chat.exe --dry-run @notes\question.txt notes\chunks.txt
```

`@` 开头表示从 UTF-8 文件读取问题。**Windows 上一定要用这种方式**——PowerShell 直接传中文参数会乱码。只打印 prompt，不调用模型，几秒出结果，用来确认检索到了正确的笔记块。

### 第四步：接上模型，真实问答

```
.\build\Release\ai_notes_chat.exe "E:\llama.cpp\build\bin\Release\llama-cli.exe" "models\qwen2.5-0.5b-instruct-q4_k_m.gguf" @notes\question.txt notes\chunks.txt
```

模型加载几秒后输出回答。底部若停在 `>` 是 llama-cli 的交互模式，答完可以直接关掉终端（或按 `Ctrl+C`）。

## 踩过的坑与解法（这是这份文档最值的部分）

1. **中文路径导致 llama.cpp 编译失败**：报 `MSB8084: CL.exe 的结构化输出无效`。根因是中文目录名 + 并行编译触发 MSVC 已知 bug。解法：把 llama.cpp 移到纯英文路径（`E:\llama.cpp`）重新编译。
2. **控制台中文乱码**：程序里用 `SetConsoleOutputCP(CP_UTF8)` 解决。
3. **PowerShell 传中文参数乱码**：改用 `@文件` 从 UTF-8 文件读问题。
4. **`_popen` 报 `The system cannot find the path specified.`**：C++ 里调用 llama-cli 时，命令字符串若以引号开头会触发 cmd.exe 的解析 bug。解法：exe 路径不加引号（路径无空格），只有模型和 prompt 路径加引号。
5. **终端停在 `>` 后输入被吃掉**：llama-cli 交互模式下粘贴的命令会被当成聊天内容，看起来像"命令没执行"。解法：关掉终端重新开一个，别在 `>` 后面打字。
6. **`question.txt` 被当成笔记读进去**：`prepare_notes.py` 里加了 `skip` 集合，排除程序自己生成的辅助文件。
7. **改了源码没重新编译**：看到的行为和代码对不上，十有八九是这个。

## 设计取舍

- **不直接链接 libllama**：通过进程调用 `llama-cli.exe`，避免绑定 llama.cpp 内部 API 版本，编译只要标准 C++ 编译器。
- **检索用 2 字窗口匹配**：中文没有空格，这是不引入分词库的前提下最简单的方案。缺点是会误匹配（比如问"量化"可能带进 Transformer 段）。
- **prompt 里写死指令**：`"你是课程笔记助手……必须用中文回答"`，一句话就能控制模型行为，改这行的效果很直观。
- **Python 只做预处理**：C++ 是主力，Python 只用到文件读写和字符串处理。

## 可以改进的地方（按难度递增）

1. 检索加停用词，减少误匹配（当前"量化"会撞进 Transformer 段）
2. 把命令行参数改成交互式输入循环
3. 用嵌入模型做向量检索，替换关键词匹配
4. 换更大的模型（1.5B / 3B）提升回答质量
5. 给程序加一个简单的图形界面
