#pragma once

#include <mach/mach.h>
#include <iostream>

namespace long_probe {

inline bool resources() {
  // Bytes in this process. Darwin physical footprint is neither Windows
  // private commit nor Linux anonymous RSS. Do not combine those series.
  task_vm_info_data_t vm{};
  mach_msg_type_number_t count = TASK_VM_INFO_COUNT;
  if (task_info(mach_task_self(), TASK_VM_INFO, reinterpret_cast<task_info_t>(&vm), &count) != KERN_SUCCESS ||
      count < TASK_VM_INFO_REV1_COUNT || !vm.resident_size || !vm.resident_size_peak) return false;
  std::cout << " phys_footprint=" << vm.phys_footprint << " resident=" << vm.resident_size
            << " peak_resident=" << vm.resident_size_peak << std::endl;
  return true;
}

} // namespace long_probe
