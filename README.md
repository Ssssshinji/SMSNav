# SMS-Nav（Scalable Multi-Size Navigation）

用**一张 NavMesh** 驱动多种体型的 AI 怪物。

传统做法是给每种体型各烘焙一张 NavMesh（Small / Medium / Large / Huge），内存和烘焙时间翻倍，且不同体型之间无法共享寻路数据。SMS-Nav 只烘焙一张 NavMesh，通过 **Recast 多边形的位标记（bitwise poly flags）** 记录每条走廊的物理宽度，再在寻路时根据 AI 胶囊体半径动态过滤，实现"体型决定能走哪条路"。

- 引擎版本：**Unreal Engine 5.7**
- 插件模块：`SMSNav`（Runtime）+ `SMSNavEditor`（Editor）
- 无任何二进制资源依赖，纯 C++ 实现

---

## 效果

| 体型组 | 胶囊半径 | 可通过的最小走廊宽度（物理） |
| ------ | -------- | ---------------------------- |
| Small  | 22 cm    | ≥ 44 cm                      |
| Medium | 45 cm    | ≥ 90 cm                      |
| Large  | 80 cm    | ≥ 160 cm                     |
| Huge   | 120 cm   | ≥ 240 cm                     |

同一张 NavMesh 上，半径 22 cm 的小怪能钻进 80 cm 的窄道，半径 240 cm 的大怪会自动绕去 320 cm 的宽道；寻路代码只需要给 `MoveTo` 指定 `SMSNavQueryFilter`，不需要按体型写任何分支。

## 工作原理

```mermaid
flowchart LR
    A[NavMesh 生成完成] --> B[遍历所有多边形]
    B --> C[对每条实心边 raycast<br/>测最小走廊宽度]
    C --> D[物理宽度 = 测量宽度<br/>+ 2 × BaseAgentRadius]
    D --> E[按半径组写入<br/>位标记 poly flags]
    E --> F[寻路请求]
    F --> G[SMSNavQueryFilter<br/>读取 Querier 胶囊半径]
    G --> H[IncludeFlags = 该体型的位]
    H --> I[Detour 只走<br/>位全包含的多边形]
    I --> J[SMSNavPathFollowingComponent<br/>按半径做路径偏移]
```

1. **测量**：`SMSNavPolyFlagModifier` 遍历 Recast 每个 tile 的每个多边形，对每条实心边（`neis[i] == 0`，即物理墙）从边中点沿内法线向多边形内部发射 `dtNavMeshQuery::raycast`，自动穿过相连多边形直到撞墙，取所有实心边中的最小距离作为走廊"测量宽度"。
2. **补偿**：NavMesh 生成时边界向墙内收缩了 `AgentRadius`，所以 `物理宽度 = 测量宽度 + 2 × BaseAgentRadius`。
3. **标记**：对所有满足 `2 × 组半径 ≤ 物理宽度` 的体型组置位。**位是累积的**——宽走廊包含所有更窄组的位（例：Huge 走廊同时具有 Small/Medium/Large/Huge 四个位）。
4. **过滤**：`USMSNavQueryFilter` 开启 `bInstantiateForQuerier`，每个寻路请求都会拿到 Querier（Pawn 或 Controller），读取其胶囊半径判断所属体型组，把 `IncludeFlags` 设为该组对应的位。Detour 的过滤条件是 `(poly.flags & IncludeFlags) == IncludeFlags`，因此缺少该位的窄走廊会被排除。
5. **路径偏移**：`USMSNavPathFollowingComponent` 在路径下发/更新时，把路径点按 `胶囊半径 - BaseAgentRadius` 向外推，避免大体积怪物在走廊拐角处切角穿墙。

NavMesh 每次生成完成后，`USMSNavWorldSubsystem` 会自动重新计算并写入所有 poly flags（编辑器、PIE、打包运行时都生效）。

## 仓库结构

```
SMSNavDemo.uproject          # 最简 Demo 工程（可直接打开运行）
Config/                      # 工程配置（含 SMS-Nav 默认参数）
Source/SMSNavDemo/           # Demo 模块：运行时生成场景 + 4 只不同体型怪物
└── Plugins/SMSNav/          # 插件本体，可直接复制到任意工程使用
    ├── SMSNav.uplugin
    └── Source/
        ├── SMSNav/          # 运行时模块
        └── SMSNavEditor/    # 编辑器模块
```

## 快速开始

1. 把 `Plugins/SMSNav` 复制到你自己的工程 `Plugins/` 目录（或直接打开本 Demo 工程），在 `.uproject` 中启用插件。
2. 重新生成工程文件并编译。
3. 打开 **Project Settings → Plugins → SMS-Nav** 配置参数（见下表）。
4. 让 AI 的 `MoveTo` 使用 `SMSNavQueryFilter`（见下面的用法示例）。
5. 如有需要，把 `AIController` 的 `PathFollowingComponent` 换成 `USMSNavPathFollowingComponent` 以获得路径偏移。
6. 重新生成 NavMesh。插件会自动写入 poly flags，可以用控制台命令 `SMSNav.DrawPolyFlags` 查看结果。

> ⚠️ **`BaseNavMeshAgentRadius` 必须与 Navigation Mesh 生成时使用的 Agent Radius 一致**（默认 34.5 cm），否则宽度补偿会算错。

## 配置项

Project Settings → Plugins → SMS-Nav（保存到 `Config/DefaultGame.ini`）：

| 配置项 | 默认值 | 说明 |
| ------ | ------ | ---- |
| `RadiusGroupValues` | Small=22 / Medium=45 / Large=80 / Huge=120 | 每个体型组的胶囊半径（cm），寻路过滤与宽度标记都以此为准 |
| `BaseNavMeshAgentRadius` | 34.5 | 生成 NavMesh 时使用的 Agent 半径，用于宽度补偿 |
| `bEnablePathOffset` | true | 是否启用路径偏移 |
| `PathOffsetStrategy` | EngineDefault | 偏移策略：`EngineDefault`（UE 自带 `OffsetFromCorners`）或 `RaycastBisector`（射线二分线，按半径外推并夹在墙前） |
| `RaycastBisectorTraceMultiplier` | 1.5 | RaycastBisector 向外探测距离 = 净偏移量 × 该系数 |
| `MinPathPointsForOffset` | 3 | 路径点少于此值（直连）时不做偏移 |
| `bDebugDrawPolyFlags` | false | 每次生成后绘制 poly 颜色 |
| `bDebugDrawPath` | false | 绘制 AI 路径（绿=偏移前，红=偏移后） |
| `DebugDrawPathDuration` | 5.0 | 调试绘制持续时间（秒） |

## 用法示例

### C++：替换 PathFollowingComponent

```cpp
#include "SMSNavPathFollowingComponent.h"

AMyAIController::AMyAIController(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer.SetDefaultSubobjectClass<USMSNavPathFollowingComponent>(
          TEXT("PathFollowingComponent")))
{
}
```

### C++：带体型过滤的 MoveTo

```cpp
#include "SMSNavQueryFilter.h"

FAIMoveRequest MoveRequest(TargetLocation);
MoveRequest.SetNavigationFilter(USMSNavQueryFilter::StaticClass());
MoveRequest.SetAcceptanceRadius(50.f);
Controller->MoveTo(MoveRequest);
```

### 蓝图

`Move To`（NavMesh 版本）节点的 **Filter Class** 选择 `SMSNavQueryFilter` 即可，不需要额外设置。

### StateTree

插件提供任务节点 **SMS Nav Move To**（`FSMSNavMoveToTask`），行为与引擎自带 MoveTo 任务一致，但自动注入 `SMSNavQueryFilter`。此外它针对**动态目标**做了二次校验：如果 AI 到达旧位置时目标已经跑开，会自动重新发起 `MoveTo` 而不是错误地判定成功。

### 调试

```
SMSNav.DrawPolyFlags [持续时间秒]
```

在视口中按最小可通过体型给 NavMesh 上色：**绿 = Small、黄 = Medium、青 = Large、红 = Huge**。日志类别为 `LogSMSNav`，每次生成会输出多边形数量与宽度分布统计。

## 最简 Demo

工程本身就是一个最小可运行 Demo：**没有任何二进制地图资源**，场景完全由 C++ 在运行时生成。

- **场景**：东西两个房间，中间只有 4 条宽度分别为 80 / 150 / 200 / 320 cm 的平行走廊。
- **怪物**：4 只胶囊半径 22 / 45 / 80 / 120 cm（对应 Small/Medium/Large/Huge）的怪物同时从西房间出发走向东房间正对面。
- **预期**：每只怪物只会选择宽度足够容纳自己的走廊；屏幕左上角显示到达进度，日志中可以看到每个怪物所选路径与到达信息。
- **默认地图**：`/Engine/Maps/Entry`（引擎自带空地图），启动即运行 Demo。

运行方式：

1. 用 UE 5.7 打开 `SMSNavDemo.uproject`，编译后直接 **Play**。
2. 或无头运行（用于 CI / 日志验证，4 只怪物全部到达后自动退出）：

```powershell
& "E:\Program Files\Epic Games\UE_5.7\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "E:\UE55Projects\SMSNav\SMSNavDemo.uproject" -game -nullrhi -SMSNavAutoQuit -LiveCoding=false -log -stdout
```

Demo 的 `Config/DefaultGame.ini` 使用 `PathOffsetStrategy=EngineDefault`。`RaycastBisector` 更激进（偏移量 = 胶囊半径 - 基础半径），在走廊余量很小（如 80 cm 半径怪物走 200 cm 走廊）时会把路径点推到贴墙的拐角，怪物会卡住；这一点在下面的"已知限制"里有说明。

## 已知限制

- 目前固定 **4 个体型组**（蓝图枚举底层是 uint8，实际使用 4 个 bit）；如需更多组需要扩展枚举与位宽。
- 走廊物理宽度必须 **≥ 2 × BaseNavMeshAgentRadius**（默认 69 cm），否则 NavMesh 里根本不存在通道，任何体型都无法通过——这是单张 NavMesh 的固有限制。
- 宽度测量基于 NavMesh 多边形，`BaseNavMeshAgentRadius` 越小测量越精细，但 NavMesh 本身也会更破碎。
- **Cell Size 会决定窄通道能不能生成**：NavMesh 是按 `Cell Size`（Project Settings → Navigation Mesh → Cell Size，默认 19 cm）栅格化生成的，走廊在栅格上的净宽约为 `(物理宽度 - 2 × AgentRadius) / CellSize` 个格子。Cell Size 偏大时，为小体型准备的窄通道（比如 80 cm）可能只剩 1~2 个格子，经过轮廓简化和区域合并后**整段从 NavMesh 中消失**——这时不是"Small 过不去"，而是所有体型都过不去，插件的宽度测量和位标记也无从谈起。想让更小的体型钻更窄的通道，就要同步调小 Cell Size 并重新生成 NavMesh；代价是生成时间和内存成倍增加，可按"最窄通道净宽 ≥ 3 个格子"来估算。
- `RaycastBisector` 偏移只处理路径的内部点，起点和终点不移动；两点直连路径不做偏移。
- `RaycastBisector` 的偏移量等于 `胶囊半径 - BaseNavMeshAgentRadius`，当走廊物理余量小于该值时，路径点会被推到贴墙的拐角，大体积怪物可能卡住（Demo 中 80 cm 半径走 200 cm 走廊即为此情况），因此 Demo 使用 `EngineDefault` 策略。
- 路径偏移按**路径内容**去重：`RequestMove()`（内部会调用 `OnPathUpdated()`）和后续的路径更新事件都走同一个入口，同一份路径点只偏移一次；引擎重新寻路、路径点发生变化后会重新偏移，不会叠加。
- 每次 NavMesh 生成完成后会重算全部多边形的标志（每个多边形对每条实心边做一次 Detour raycast），超大世界的首次生成会有额外耗时，具体见 `LogSMSNav` 中的统计。
- StateTree 任务在"目标移动后重新发请求"的分支里只带部分参数（验收半径、过滤器等），其余参数未复制，代码中有注释说明。

## License

暂未添加许可证。若需开源分发，请补充 `LICENSE` 文件。
