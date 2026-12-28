#include "client/fastdeploy.h"

#include "client/adb_client.h"

void fastdeploy_set_agent_update_strategy(FastDeploy_AgentUpdateStrategy) {}

int get_device_api_level() {
    return 0;
}

std::optional<com::android::fastdeploy::APKMetaData> extract_metadata(const char*) {
    error_exit("fastdeploy is not supported in this standalone build");
}

unique_fd install_patch(int, const char**) {
    error_exit("fastdeploy is not supported in this standalone build");
}

unique_fd apply_patch_on_device(const char*) {
    error_exit("fastdeploy is not supported in this standalone build");
}

int stream_patch(const char*, com::android::fastdeploy::APKMetaData, unique_fd) {
    error_exit("fastdeploy is not supported in this standalone build");
}
