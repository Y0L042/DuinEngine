#pragma once

#include <daScript/daScript.h>
#include <daScript/simulate/simulate.h>

namespace duin
{

class DasLogAgent : public das::DebugAgent
{
  public:
    bool isCppOnlyAgent() const override;
    bool onLog(das::Context *ctx, const das::LineInfo *at, int level, const char *text) override;
};

void InstallDasTextSink();
void RemoveDasTextSink();

void InstallDasLogAgent();
void RemoveDasLogAgent();

} // namespace duin
