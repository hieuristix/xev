#pragma once

namespace xev {

enum struct TASK_OP : uint8_t {
  WRITE_COLOR_ATTACHMENT,
  WRITE_DEPTH_ATTACHMENT,
  WRITE_COMPUTE,
  READ_SHADER,
  READ_VERTEX_BUFFER,
  TRANSFER_SRC,
  TRANSFER_DST,
  PRESENT,
};

struct TaskResource {
};

struct TaskGraph {
  TaskGraph() = default;
  ~TaskGraph() = default;
};

}
