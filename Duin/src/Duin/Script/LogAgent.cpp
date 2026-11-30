#include "dnpch.h"
#include "LogAgent.h"
#include <Duin/Core/Debug/DNLog.h>
#include <daScript/misc/string_writer.h>
#include <string>

namespace
{
constexpr const char *kDasLogAgentCategory = "duin_log";

void DasTextSink(const char *text)
{
    static std::string pending;
    if (!text)
        return;
    pending += text;
    size_t nl;
    while ((nl = pending.find('\n')) != std::string::npos)
    {
        std::string line = pending.substr(0, nl);
        pending.erase(0, nl + 1);
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (line.empty())
            continue;
        if (line.find("error[") != std::string::npos || line.rfind("[E]", 0) == 0)
            DN_DAS_ERROR("{}", line);
        else if (line.find("warning[") != std::string::npos || line.rfind("[W]", 0) == 0)
            DN_DAS_WARN("{}", line);
        else
            DN_DAS_INFO("{}", line);
    }
}
} // namespace

bool duin::DasLogAgent::isCppOnlyAgent() const
{
    return true;
}

bool duin::DasLogAgent::onLog(das::Context *, const das::LineInfo *at, int level, const char *text)
{
    std::string msg = text ? text : "";
    while (!msg.empty() && (msg.back() == '\n' || msg.back() == '\r'))
        msg.pop_back();
    std::string where = (at && at->fileInfo) ? at->describe() : std::string();

    if (level >= das::LogLevel::critical)
        DN_DAS_FATAL("{} {}", msg, where);
    else if (level >= das::LogLevel::error)
        DN_DAS_ERROR("{} {}", msg, where);
    else if (level >= das::LogLevel::warning)
        DN_DAS_WARN("{} {}", msg, where);
    else if (level >= das::LogLevel::info)
        DN_DAS_INFO("{}", msg);
    else if (level >= das::LogLevel::debug)
        DN_DAS_DEBUG("{}", msg);
    else
        DN_DAS_TRACE("{}", msg);
    return true;
}

void duin::InstallDasTextSink()
{
    das::setTextPrinterSink(&DasTextSink);
}

void duin::RemoveDasTextSink()
{
    das::setTextPrinterSink(nullptr);
}

void duin::InstallDasLogAgent()
{
    das::installDebugAgent(das::make_smart<DasLogAgent>(), kDasLogAgentCategory, nullptr, nullptr);
}

void duin::RemoveDasLogAgent()
{
    das::deleteDebugAgent(kDasLogAgentCategory, nullptr, nullptr);
}
