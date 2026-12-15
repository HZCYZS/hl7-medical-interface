# 医疗检测设备与 LIS 的 HL7 通信接口

Contributed to a paid project integrating a diagnostic device with a laboratory information system. The C++ interface translates JSON and HL7 messages and correlates responses with outgoing requests.

## 背景与使用场景

设备侧需要以业务数据发起结果上报和查询。接口将数据编排为消息段，发送给 LIS，再将查询返回的数据转换为设备侧可用的结构。

## 系统与数据流

设备业务数据（JSON）→ C++ 转换 → TCP → LIS；返回数据 → 分帧与段解析 → 应答核对 → 结构化查询结果

## 我的角色

企业项目合作开发者（有偿项目）。参与约两个月的有偿企业项目合作，为检测设备与实验室信息系统（LIS）开发通信接口。项目以 C++ 实现 JSON 与 HL7 消息转换、TCP 收发和应答关联，支持结果上报与查询。

## 接口实现

结果上报使用 ORU^R01；需要应答时，接口核对消息控制 ID 和 AA 状态。查询使用 QRY^Q02，先检查确认与查询状态，再接收结果并回送 ACK。查询数据在接口实现中按 DSR^Q03 处理。

## 项目源码

这里收录的是我在合作期间编写并交接的阶段版本，用于后续开发。

- [hl7_api.cpp](src/hl7_api.cpp)实现 HL7 消息与 JSON 转换、TCP 通信和应答处理。
- [log_to_fd.cpp](src/log_to_fd.cpp)提供日志输出，[utf8_gbk.h](src/utf8_gbk.h)处理字符编码转换。
- [build.arm.sh](src/build.arm.sh)使用 `arm-linux-gnueabihf-g++`，构建目标为 ARM Linux 共享库 `Debug/hl7_api.so`。脚本会重建 `Debug/` 目录。
- JSON 处理依赖 nlohmann/json 3.11.3。随源码附有[该依赖的 MIT 许可](src/LICENSE.nlohmann-json)。

## 演示

[虚构应答报文与字段解读](examples/ack.md)

如招聘流程需要核验项目合作经历，可在后续环节提供相应材料。

## 查询时序

```mermaid
sequenceDiagram
 participant D as 设备接口
 participant L as LIS
 D->>L: QRY^Q02 查询
 L-->>D: 确认与查询状态
 L-->>D: 查询数据
 D->>L: ACK 确认收到
```
