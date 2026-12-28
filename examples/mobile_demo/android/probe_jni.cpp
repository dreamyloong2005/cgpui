#include "../core_probe.h"

#include <jni.h>

extern "C" JNIEXPORT jint JNICALL
Java_org_cgpui_probe_ProbeActivity_runProbe(JNIEnv*, jclass) {
  return cgpui_mobile_probe();
}
