<!-- SPDX-License-Identifier: MIT -->

# 热点模式

在热点模式中，电台作为 DMR 调制解调器，供运行 MMDVMHost、Pi-Star 或类似主机的电脑使用。主机把电台接入 DMR 网络（BrandMeister、TGIF 等）。电台在一个频率上承载附近电台的收发呼叫。电台通过串口使用 MMDVM 调制解调器协议。有 USB 的电台使用 USB 串口；没有 USB 的电台使用编程线（[电台参考](23-radios.md)）。

部分电台还可以作为 YSF 热点（[YSF 热点](#ysf-hotspot)）。

有些电台的默认镜像不含热点模式。这些电台上**工具 > 热点**会变暗。[电台参考](23-radios.md)列出这些电台，并说明热点模式在哪里已验证。

## 你需要什么

- 一台装有 MMDVMHost 的电脑（Linux、macOS），或树莓派上的 Pi-Star 类镜像。
- 电台的 USB 线，或没有 USB 的电台的编程线。
- 不需要编解码器：电台直接转发 DMR 帧，不解码语音。
- **设置 > 连接 > 允许热点**开启（默认）。

## 设置 MMDVMHost

把 MMDVMHost 的调制解调器指向电台的串口，并作为单工 DMR 热点运行。`MMDVM.ini` 中重要的部分：

```
[General]
Duplex=0

[Info]
RXFrequency=438800000
TXFrequency=438800000

[Modem]
Protocol=uart
UARTPort=/dev/ttyACM0
UARTSpeed=115200

[DMR]
Enable=1
ColorCode=1

[DMR Network]
Enable=1
Slot1=0
Slot2=1
```

- USB 上，Linux 的端口是 `/dev/ttyACM0`（或下一个编号），macOS 上是 `/dev/cu.usbmodem...`。电台的 USB ID 是 1FC9:0094。
- 收发使用同一频率，且位于电台频段内（[电台参考](23-radios.md)）。
- 电台只使用时隙 2：请启用网络时隙 2，禁用时隙 1。
- USB 上忽略波特率。115200 即可。
- 关闭其他模式（D-Star、YSF、P25、NXDN、POCSAG、FM）。启用 DMR 时，电台只作为 DMR 热点，并忽略其他模式，包括 YSF。POCSAG 会被接受，但电台从不发送寻呼。要使用 YSF 热点，请关闭 DMR，并按 [YSF 热点](#ysf-hotspot)设置。

在 Pi-Star 类镜像中，选择电台串口上的 USB MMDVM 调制解调器并使用上述设置。

电台向主机报告自己为“RadioFoundry”、电台型号（例如“RadioFoundry XR-100UV”）以及固件版本。

## 启动

当主机打开端口并发送第一个 MMDVM 请求时，电台会自行进入热点模式。屏幕切换到热点屏幕。

<img src="../ux/screens/160x120i5/hotspot.png" width="200" alt="热点屏幕">

热点屏幕显示：

- 状态：STARTING、READY、附近电台讲话时的 RX RF、网络呼叫发出时的 TX NET；
- 频率、色码和功率；
- 最近的呼叫者，最新的在最上面，每人一行：呼叫来源（附近电台为“RF”，网络为“Net”）、呼叫者的 DMR ID 和距今多久。仍在进行的呼叫显示“now”。最新一行还显示通话组。在窄屏上，ID 或通话组较长的行不显示时间或“now”。

再次听到的呼叫者会移到最上面。屏幕按可容纳的行数列出呼叫者，最多 10 个。列表一直保留到电台关机，热点停止后再启动也不会清除。屏幕太小、放不下列表时，热点屏幕只显示当前或最近一次呼叫，含来源、呼叫者和通话组。

如需在呼叫进行时点亮屏幕，请在“设置 > 显示”中开启**热点呼叫时亮屏**（[设置](17-settings.md)）。此项默认关闭。

**OK**、**6**（工具）、**3**（热点）显示如何启动热点模式。运行期间，该页面有“停止热点”行。

## YSF 热点

电台也可以作为 YSF 热点的调制解调器，让附近的 YSF 电台通过你的电脑进入 YSF 房间。电台直接转发 YSF 帧，不需要语音编解码器。[功能矩阵](../feature-matrix.md)显示哪些电台提供 YSF 热点（`HOTSPOT_YSF`）。

电台一次只运行一种模式，模式由主机决定。启用 YSF 并禁用 DMR 时，电台是 YSF 热点。启用 DMR 时，即使同时启用了 YSF，电台仍是 DMR 热点。

在主机上运行单工热点，收发使用同一频率。`MMDVM.ini` 中与 YSF 相关的部分：

```
[General]
Duplex=0

[Info]
RXFrequency=438800000
TXFrequency=438800000

[DMR]
Enable=0

[DMR Network]
Enable=0

[System Fusion]
Enable=1

[System Fusion Network]
Enable=1
```

`[Modem]` 中的串口设置同上。在 Pi-Star 类镜像中，开启 YSF 模式并关闭所有 DMR 选项。发射功率的设置方式与 DMR 相同：`RFLevel` 保持 100 时，电台使用自身设置的功率。

YSF 房间在主机上选择，而不是在电台上。与热点通话的电台请在热点频率上选择 YSF 模式，并让 **RX DG-ID** 保持 00（[VFO 中的 YSF](07-channels-zones-vfo.md#ysf-in-the-vfo)）。

热点屏幕与 DMR 时相同，区别如下：

- 在较大的屏幕上，状态栏的模式显示为 YSF；
- 色码和功率的位置改为显示“YSF”和发射功率；
- 呼叫者按呼号列出（附近电台如“RF N1ABC”，网络呼叫如“Net N1ABC”），而不是按 ID 和通话组。

<img src="../ux/screens/240x320/hotspot_ysf_history.png" width="200" alt="列出最近 YSF 呼叫者的热点屏幕">

<img src="../ux/screens/160x120i5/hotspot_ysf.png" width="200" alt="YSF 热点的热点屏幕">

启动和停止方式与 DMR 相同。

## 热点模式期间

- **\*** 在热点屏幕和诊断页面之间切换。
- **PTT** 不发射（“热点模式：PTT 关闭”）。
- 其他任何键显示“热点开启：按 OK 停止”。
- 若主机请求 CW 标识，电台会以 FM 在热点频率上发送摩尔斯码，然后恢复 DMR 或 YSF 热点。摩尔斯为每分钟 20 词、800 Hz。

## 停止

电台在以下情况离开热点模式并返回其信道：

- 你按 **OK** 或长按 **返回**（“热点已停止”）；
- 主机关闭端口，或 USB 线被拔出；
- 主机 20 秒内没有发送任何内容。

要完全阻止电台进入热点模式，请关闭**设置 > 连接 > 允许热点**。

## MMDVM SFR（单频中继）

在 MMDVM SFR 中，热点把在时隙 1 听到的呼叫在同一频率的时隙 2 上重发，同时把呼叫发往网络。直通模式下附近的电台能同时听到。并非每款电台都支持（[电台参考](23-radios.md)）。

主机以双工方式运行并令收发频率相同（`Duplex=1`，`RXFrequency` = `TXFrequency`）即可开启 MMDVM SFR。设为 `Duplex=0` 或不同频率则关闭。

空中测得的转发时序见[电台参考](23-radios.md)。

## 独立 SFR

实验性：通过独立 SFR 的呼叫尚不能可靠接通，某些电台之间完全不通。哪些地方失败、在哪款电台、以及变通方法见[按电台列出的已知问题](../spec/sfr.md#6-known-issues-by-radio)。

信道可以是单频中继，或作为其用户的电台，无需主机。请在电台频率编辑器中设置信道的 SFR 角色。信道必须只有一个频率（收发相同）。

| 角色 | 电台的行为 |
|---|---|
| 中继（Rpt、Rpt Moto） | 把入向时隙上听到的每个呼叫在另一时隙上延迟 90 ms 重发。PTT 关闭（“中继信道”）。转发时电台显示接收；发送时红色 LED 点亮。发射被禁止、电量严重不足或扫描/双守候运行时，它保持普通信道，条件解除后继续转发。**设置 > 通话与收听 > SFR CW 标识**会使其在有通话后每 5 到 30 分钟以摩尔斯码发送呼号 |
| 用户（User、ERDM） | 在中继台的节拍下于入向时隙通话。播放中继台转发的呼叫副本。**设置 > 通话与收听 > SFR 接收**还可取用通话者自己的副本：先到的那份，或两份都用，每个损坏帧取自另一份（双路接收） |

同一频率上的所有电台必须使用相同的入向时隙。入向时隙为 2 的用户在时隙 1 上收听，因此仍能听到设为入向时隙 1 的用户：两种配置不能共用同一频率。SFR 上没有 CACH：用户跟随中继台的时隙同步。**工具 > 单频中继**显示信道角色、时隙以及中继台当前的动作。详情见 [docs/spec/sfr.md](../spec/sfr.md)。

## 两台电台组成双工中继

实验性：两台电台各自接在一台电脑的不同端口上，组成一个全双工中继。一台接收，另一台发射。两者的镜像都需要支持分离双工。[功能矩阵](../feature-matrix.md)显示哪些电台提供该功能。电脑运行 `tools/split_duplex_host.py`。时隙编号仍在台架上检查。详情见 [docs/spec/split-duplex.md](../spec/split-duplex.md)。
