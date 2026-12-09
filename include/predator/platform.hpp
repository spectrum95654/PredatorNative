#pragma once
#include <windows.h>
#if !defined(_M_X64)
#error PredatorNative requires AMD64/x64 MSVC.
#endif
namespace predator {
// Throws if the machine is not the tested model/BIOS.
void require_supported_machine();
SYSTEM_POWER_STATUS power_status();
void require_ac50();
class OperationLock { HANDLE h_=nullptr;public: OperationLock();~OperationLock();OperationLock(const OperationLock&)=delete;OperationLock& operator=(const OperationLock&)=delete;};
}
