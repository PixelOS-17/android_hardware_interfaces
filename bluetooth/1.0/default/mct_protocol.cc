//
// Copyright 2017 The Android Open Source Project
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
// http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.
//

#include "mct_protocol.h"

#include <assert.h>

#define LOG_TAG "android.hardware.bluetooth-hci-mct"
#include <utils/Log.h>

#include <fcntl.h>

namespace android {
namespace hardware {
namespace bluetooth {
namespace hci {

MctProtocol::MctProtocol(int* fds, PacketReadCallback event_cb, PacketReadCallback acl_cb)
    : event_cb_(event_cb),
      acl_cb_(acl_cb),
      event_packetizer_([this]() { OnEventPacketReady(); }),
      acl_packetizer_([this]() { OnAclDataPacketReady(); }) {
    for (int i = 0; i < CH_MAX; i++) {
        uart_fds_[i] = fds[i];
    }
}

size_t MctProtocol::Send(uint8_t type, const uint8_t* data, size_t length) {
  if (type == HCI_PACKET_TYPE_COMMAND)
    return WriteSafely(uart_fds_[CH_CMD], data, length);
  if (type == HCI_PACKET_TYPE_ACL_DATA)
    return WriteSafely(uart_fds_[CH_ACL_OUT], data, length);
  if (type == HCI_PACKET_TYPE_UNKNOWN) {
    ALOGE("%s: Unknown packet sent", __func__);
    return 0;
  }
  LOG_ALWAYS_FATAL("%s: Unimplemented packet type = %d", __func__, type);
  return 0;
}

size_t MctProtocol::WriteSafely(int fd, const uint8_t* data, size_t length) {
  size_t remaining_bytes = length;
  while (remaining_bytes > 0) {
    ssize_t ret = TEMP_FAILURE_RETRY(write(fd, data, remaining_bytes));
    if (ret == -1) {
      if (errno == EAGAIN) continue;
      ALOGE("%s error writing to UART (%s)", __func__, strerror(errno));
      break;
    } else if (ret == 0) {
      ALOGE("%s zero bytes written - something went wrong...", __func__);
      break;
    } else if (ret == remaining_bytes) {
      return length;
    }
    remaining_bytes -= ret;
    data += ret;
  }
  return length - remaining_bytes;
}

void MctProtocol::OnEventPacketReady() {
  PacketReadCallback cb = event_cb_;
  HciPacketType type = event_packetizer_.GetPacketType();
  const std::vector<uint8_t>& data = event_packetizer_.GetPacket();
  cb(data);
}

void MctProtocol::OnAclDataPacketReady() {
  PacketReadCallback cb = acl_cb_;
  HciPacketType type = acl_packetizer_.GetPacketType();
  const std::vector<uint8_t>& data = acl_packetizer_.GetPacket();
  cb(data);
}

}  // namespace hci
}  // namespace bluetooth
}  // namespace hardware
}  // namespace android
