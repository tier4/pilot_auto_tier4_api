# /api/external/get/route_start_lane_candidates

## Classification

- Behavior: Topic (2.0 Hz)
- DataType: tier4_external_api_msgs/msg/RouteStartLaneCandidates

## Description

車両の現在位置から、ルートの始点として許容可能なレーン（lanelet）の候補を取得する。
[/api/routing/set_route](https://docs.autoware.org/main/design/autoware-architecture-v1/interfaces/ad-api/list/api/routing/set_route/) でルートを設定する際に、ルートの始点となるレーンを選ぶ目的で使用する。
候補は車両が現在いるレーンと一致するとは限らない。例えば車両が路肩にいる場合は、路肩はルートに含められないため、隣の車線を候補とする。

## Requirement

- 自己位置を基準として、ルートの始点として許容可能なレーンの候補をすべて取得できること。
- 取得した候補の中から始点レーンを選んでルートを設定した場合、planning がそのレーンを現在レーンとして認識すること。
- rule-based の planner（behavior_path_planner）と AI ベースの planner（diffusion_planner / ml_planner）のどちらの構成でも、上記を満たすこと。

## Preconditions

- 候補を受信してからルートを設定するまでの間に、車両が移動しないこと。
- 後述する [Constraints](#constraints) と [Route Constraints](#route-constraints) を満たすこと。

## Interface

```txt
builtin_interfaces/Time stamp
bool available
int64[] ids
```

| Name      | Type                      | Description                                                                                   |
| --------- | ------------------------- | --------------------------------------------------------------------------------------------- |
| stamp     | `builtin_interfaces/Time` | 判定に使った自己位置の時刻。`available` が false のときは配信時刻。                           |
| available | `bool`                    | 判定できた場合は true。計算に必要な情報が揃っておらず判定できない場合は false。               |
| ids       | `int64[]`                 | ルートの始点として許容可能な lanelet の ID。優先度の高い順。`available` が false のときは空。 |

## Behavior

一定周期で自己位置を基準に判定し、車両位置にある lanelet の種類に応じて、次のように候補を配信する。

- 車線（subtype が `road` の lanelet）: 下表の条件をすべて満たす lanelet を候補とする。
- 路肩（subtype が `road_shoulder` の lanelet）: 下表の条件をすべて満たす路肩について、その路肩と境界を共有する車線を候補とする。
  - 路肩はルートに含められないため、路肩自身は候補にしない。
  - 路肩と境界を共有する車線がない場合は、その路肩からは候補を出さない。
- 両方に該当する場合は、それぞれの候補をまとめて配信する。

| 条件                           | 初期値     |
| ------------------------------ | ---------- |
| 車両位置が lanelet 内にある    | 距離 0 m   |
| lanelet の向きと車両の向きの差 | 45° 以内   |
| lanelet の高さと車両の高さの差 | 1.5 m 以内 |

- lanelet の高さは、車両位置での lanelet の左右の境界の z を補間して求める。
- 閾値と配信周期はパラメータで設定する（配信周期の初期値は 2.0 Hz）。
- 優先度などの付加情報は配信しない。

候補は、車両位置に近いレーンほど先頭になるように並べる。

- 距離は車両位置から lanelet の中心線までの 2D 距離、角度は lanelet の向きと車両の向きの差とする。
- 評価値「距離 + 係数 × 角度」（係数の初期値 1.0 m/rad）の小さい順に並べる。
- 路肩から得た候補も、候補の車線の中心線と向きで距離と向きの差を求める。
- 同じ lanelet が車線としても路肩経由でも候補になった場合は、1 つにまとめる。

配信内容は次のとおり。

| 状況                                                         | available | ids       |
| ------------------------------------------------------------ | --------- | --------- |
| 候補あり                                                     | true      | 候補の ID |
| 候補なし                                                     | true      | 空        |
| 自己位置の未初期化、地図の未受信など、計算に必要な情報がない | false     | 空        |

## Constraints

- クライアントは、取得した候補の中から始点レーンを 1 つ選び、ルートの最初の segment の preferred_primitive に置くこと。
  - AI ベースの planner は各 segment の preferred_primitive しか参照しないため、alternatives に置くだけでは始点として認識されない。
  - 車両が路肩にいる場合も、始点レーンには候補（路肩と境界を共有する車線）を使う。路肩はルートに含められない（[Route Constraints](#route-constraints) を参照）。
- ルートは、[Route Constraints](#route-constraints) を満たすように作成すること。
  - 満たさない場合、候補から選んだ始点レーンを置いても、planning が始点レーン以外を現在レーンとして選ぶ可能性がある。
  - この API は、この制約が満たされているかどうかを検証しない。
- `available` が false であるか、`stamp` が想定周期から大きく遅れた場合は、候補を使わないこと。
  - 遅れの許容値は通信環境に依存するため、クライアントが決める。

## Route Constraints

> この章の制約は、この API ではなく `/api/routing/set_route` の制約である。後で `set_route` の資料に移動する。

- ルートには、始点レーン以外に、車両位置と重なる lanelet を含めないこと。
  - 重なりの判定は 2D で行い、lanelet の向きや高さは問わない。
  - route_start_lane_candidates は高さで候補を絞るが、planning は高さを区別しない。そのため、候補に出ない高架上・高架下の lanelet もこの制約の対象になる。
- ルートの始点レーン以外の preferred lanelet が、車両位置の近くを通らないこと。
  - planner によっては、向きを見ずに、間引いた中心線の点との距離で始点を選ぶ。そのため、重なっていなくても近くを通る lanelet が始点として選ばれる場合がある。
- 上記を満たさない場合、planning が始点レーン以外を現在レーンとして選ぶ可能性がある。その結果、rule-based の構成では走行を開始できず、AI ベースの構成では誤ったレーンを前提に走行を開始する。
  - 周回ルート、交差点内からの発進、立体交差、対向車線を通るルートでは特に注意すること。
- ルートには、路肩（subtype が `road_shoulder` の lanelet）を含めないこと。
  - 路肩を含めてもルートの設定は成功するが、planning はルートに路肩が含まれることを想定していない。
