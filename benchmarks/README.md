# Benchmark Cases

Each direct child directory contains one ROS 2 package-generation benchmark:

```text
<package_name>/
├── description.yaml
├── metric.yaml
└── reference/          # optional authoring archive; never an Agent input
```

## Visibility

| Artifact | Coder | Evaluator |
| --- | --- | --- |
| `description.yaml` | Visible | Visible |
| `metric.yaml` | Hidden | Visible |
| `reference/` | Hidden | Hidden |

The Coder receives public intent, FRs, and an optional target environment. The
Evaluator receives the same Description plus hidden pass criteria and the
immutable generated-package artifact.

## Description Requirements

```yaml
intent:
  package_name: example_package
  summary: >-
    Describe the package purpose and primary outcome.
  scope: >-
    Describe package responsibilities and external responsibilities.

functional_requirements:
  - id: FR-1
    text: >-
      Describe one observable required behavior.

target_environment: >-
  Optionally describe the robot, sensor, or system environment.
```

Rules:

- `intent` and `functional_requirements` are required.
- `target_environment` is optional and is omitted when it adds no material
  generation context.
- `interfaces` is not part of the revised format.
- FR IDs start at `FR-1` and remain sequential.
- FR text is public to both Coder and Evaluator.
- The package name must match the case directory.

## Metric Requirements

```yaml
package_name: example_package

metrics:
  - id: FR-1
    text: >-
      Repeat the public FR-1 text exactly.
    pass_criteria:
      - id: FR-1-PC-1
        text: >-
          Describe one independently verifiable part of FR-1.
```

Rules:

- Metric FR IDs, order, and text exactly match the Description FRs.
- Every FR has at least one PC.
- PC IDs use `FR-<n>-PC-<n>` and remain sequential within their parent FR.
- A PC must be directly derivable from its public parent FR.
- A PC must not introduce a hidden behavior that the Coder was never asked to
  implement.
- PCs describe observable behavior and avoid reference-specific function names,
  callbacks, loops, helpers, source paths, and code structure.
- PC mappings contain only `id` and `text`.
- `evaluation`, `reference`, `reference_evidence`, `requirement_ids`, paths,
  anchors, snippets, and explanations are not allowed.

All current PCs are evaluated statically by framework policy. Evaluation mode
is not repeated in each PC.

## Result Aggregation

```text
all PCs under an FR pass -> FR pass
any PC under an FR fails -> FR fail
build passes + all FRs pass -> Static Gate pass
```

The Evaluator must cite candidate evidence from the generated package. Optional
reference archives are not candidate evidence and are not visible to either
Agent.

## Target Environment

Use one concise sentence when the target robot, sensor, or system context
materially affects implementation.

```yaml
target_environment: >-
  A differential-drive mobile robot equipped with a 2D lidar.
```

Do not turn this section into a topic, TF, parameter, or dependency inventory.
Platform-independent utilities may omit it.

## Optional Reference Archive

An existing case may retain `reference/` for manual provenance or historical
review. It is not required by the revised data format and must not be used by
the Evaluator to compare candidate source code. No reference evidence belongs
in `metric.yaml`.

The current registry implementation still checks for this directory and is
being migrated separately; this is a temporary loader constraint, not part of
the revised benchmark contract.

## Authoring Checklist

Before committing a case:

1. Verify the package name against the case directory.
2. Verify that Description and Metric FRs match exactly.
3. Verify sequential FR and PC IDs.
4. Verify that every PC is independently scorable whenever practical.
5. Remove implementation-specific and reference-specific wording.
6. Add a target environment only when appropriate.
7. Run the repository FR/PC validation scripts.

## Reference sources for the manipulation and localization additions

The following archives preserve upstream package files at the linked commits.
The links and dependency notes are for benchmark maintainers. Only the public
FRs define which behavior a generated package must implement.

| Case | Upstream snapshot | Reproducing the reference on Jazzy |
| --- | --- | --- |
| `open_manipulator_collision` | [ROBOTIS 4.1.3](https://github.com/ROBOTIS-GIT/open_manipulator/tree/86163c4fbc7d8aeee3cb05d5733cc589c51299ae/open_manipulator_collision) | The launch needs Xacro and the OMY-F3M model from `open_manipulator_description`. The model also resolves `realsense2_description` and `open_manipulator_bringup`. |
| `open_manipulator_teleop` | [ROBOTIS 4.1.3](https://github.com/ROBOTIS-GIT/open_manipulator/tree/86163c4fbc7d8aeee3cb05d5733cc589c51299ae/open_manipulator_teleop) | Run in a terminal with joint feedback and an arm controller. Gripper models use the `control_msgs` action interface. |
| `wheel_odometry` | [jossue-agv 6ae9a2e](https://github.com/jossue-agv/wheel_odometry/tree/6ae9a2ed54a0be6627bad4067f592e3328d1569e) | The installed node integrates wheel joint feedback relative to a local origin. Its build selects `wheel_odometry_node.cpp` and `wheel_odometry.cpp`. |
| `apriltag_localization` | [aaronreycast 1d9e0e4](https://github.com/aaronreycast/apriltag_localization/tree/1d9e0e4a98023cd5995ea3d3fd79449d0546dc34) | The installed launch supplies a sample tag map. Supply camera calibration and detections separately. |
