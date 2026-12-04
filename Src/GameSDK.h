#pragma once
#include <Windows.h>

void SendHandler(CONTEXT& ctx);
void RecvHandler(CONTEXT& ctx);
void RecvHandler2(CONTEXT& ctx);
void TraceTopSendHandler(CONTEXT& ctx);
void TraceStoneUseHandler(CONTEXT& ctx);
