#ifndef STUB_ESP_LOG_H
#define STUB_ESP_LOG_H

// Reference the tag as real logging does, without printing test output.
#define HOST_LOG_STUB(tag, fmt, ...) ((void)(tag))
#define ESP_LOGE HOST_LOG_STUB
#define ESP_LOGW HOST_LOG_STUB
#define ESP_LOGI HOST_LOG_STUB
#define ESP_LOGD HOST_LOG_STUB

#endif
