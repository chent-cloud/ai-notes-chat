// 本地 AI 笔记问答器 - C++ 主程序
// 用法: ai_notes_chat.exe <llama-cli路径> <模型.gguf路径> <问题> [笔记块文件]
//       ai_notes_chat.exe --dry-run <问题> [笔记块文件]   (只打印 prompt，不调用模型)
//
// 设计说明：本程序不直接链接 libllama，而是通过进程调用 llama-cli.exe。
// 好处是不依赖 llama.cpp 内部 API 版本，编译只需要标准 C++ 编译器。

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#ifdef _WIN32
#include <cstdlib>
#include <windows.h>
#define POPEN _popen
#define PCLOSE _pclose
#else
#define POPEN popen
#define PCLOSE pclose
#endif

static std::string read_file(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        std::cerr << "[错误] 打不开文件: " << path << "\n";
        return "";
    }
    return std::string((std::istreambuf_iterator<char>(in)),
                       std::istreambuf_iterator<char>());
}

static std::vector<std::string> load_chunks(const std::string& path) {
    std::vector<std::string> chunks;
    std::ifstream in(path);
    if (!in) {
        std::cerr << "[错误] 打不开笔记块文件: " << path << "\n";
        return chunks;
    }
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty()) chunks.push_back(line);
    }
    return chunks;
}

// 简易相关性打分：中文按 2 字窗口匹配，英文按空格分词匹配。
static int relevance(const std::string& question, const std::string& chunk) {
    int score = 0;
    for (size_t i = 0; i + 2 <= question.size(); ++i) {
        std::string token = question.substr(i, 2);
        if (token.find(' ') != std::string::npos || token.find('\n') != std::string::npos)
            continue;
        size_t pos = 0;
        while ((pos = chunk.find(token, pos)) != std::string::npos) {
            ++score;
            pos += token.size();
        }
    }
    return score;
}

static std::string one_line(const std::string& text) {
    std::string out;
    for (char c : text) {
        if (c == '\n' || c == '\r') out.push_back(' ');
        else out.push_back(c);
    }
    return out;
}

static std::string escape_quotes(const std::string& text) {
    std::string out;
    for (char c : text) {
        if (c == '"') out += "\\\"";
        else out.push_back(c);
    }
    return out;
}

static std::string build_prompt(const std::string& question,
                                const std::vector<std::string>& chunks) {
    std::vector<std::pair<int, size_t>> ranked;
    for (size_t i = 0; i < chunks.size(); ++i)
        ranked.push_back({relevance(question, chunks[i]), i});
    std::sort(ranked.rbegin(), ranked.rend());

    std::string prompt =
        "你是课程笔记助手。只根据下面的笔记回答问题，笔记里没有就说不知道，必须用中文回答。";
    int used = 0;
    for (auto& item : ranked) {
        if (item.first <= 0 || used >= 3) break;
        prompt += " 笔记" + std::to_string(++used) + ":" + chunks[item.second];
    }
    if (used == 0 && !chunks.empty()) prompt += " 笔记1:" + chunks[0];
    prompt += " 问题:" + question + " 回答:";
    return one_line(prompt);
}

static void run_model(const std::string& cli, const std::string& model,
                      const std::string& prompt) {
    // 关键：Windows 下不要把中文 prompt 放进命令行参数（_popen 走 GBK 会变乱码）。
    // 改为写入 UTF-8 文件，用 llama-cli 的 -f 从文件读取；--single-turn 让它答完自动退出。
    const std::string prompt_file = "notes/_prompt.txt";
    {
        std::ofstream out(prompt_file, std::ios::binary);
        out << prompt;
    }
    // 注意：_popen 走 cmd.exe，命令若以引号开头会触发 cmd 的路径解析 bug，
    // 报 "The system cannot find the path specified"。exe 路径不加引号（无空格），
    // 模型/prompt 路径的引号保留即可。
    std::string cmd = cli + " -m \"" + model + "\" -f \"" + prompt_file +
                      "\" --single-turn -n 256";
    std::cout << "[调用] " << cmd << "\n\n";
    FILE* pipe = POPEN(cmd.c_str(), "r");
    if (!pipe) {
        std::cerr << "[错误] 无法启动 llama-cli，请检查路径\n";
        return;
    }
    char buffer[1024];
    while (fgets(buffer, sizeof(buffer), pipe)) std::cout << buffer;
    PCLOSE(pipe);
}

int main(int argc, char* argv[]) {
#ifdef _WIN32
    // 让 Windows 控制台正确显示 UTF-8 中文
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif
    if (argc < 3) {
        std::cerr << "用法:\n"
                  << "  ai_notes_chat.exe <llama-cli路径> <模型.gguf路径> <问题> [笔记块文件]\n"
                  << "  ai_notes_chat.exe --dry-run <问题> [笔记块文件]\n";
        return 1;
    }

    std::string arg1 = argv[1];
    bool dry_run = (arg1 == "--dry-run");
    std::string question_arg = dry_run ? argv[2] : argv[3];
    std::string question;

    // 以 @ 开头表示从 UTF-8 文件读取问题，绕开 PowerShell 命令行传参编码问题
    if (!question_arg.empty() && question_arg[0] == '@') {
        question = one_line(read_file(question_arg.substr(1)));
        if (question.empty()) {
            std::cerr << "[错误] 问题文件为空或打不开: " << question_arg.substr(1) << "\n";
            return 1;
        }
    } else {
        question = question_arg;
    }

    std::string chunks_path = (argc > (dry_run ? 3 : 4))
                                  ? argv[dry_run ? 3 : 4]
                                  : "notes/chunks.txt";

    auto chunks = load_chunks(chunks_path);
    if (chunks.empty()) return 1;

    std::string prompt = build_prompt(question, chunks);
    std::cout << "[Prompt] " << prompt << "\n\n";

    if (dry_run) {
        std::cout << "[dry-run] 未调用模型\n";
        return 0;
    }
    run_model(arg1, argv[2], prompt);
    return 0;
}
