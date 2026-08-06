"""Minimal user evidence for the optional first MDLP split."""

import numpy as np

import varsculpt


x = np.arange(1.0, 21.0)
y = np.tile([0, 1], 10)

normal = varsculpt.binning(x, y, params={"minobs": 0})
forced = varsculpt.binning(
    x, y, params={"minobs": 0, "force_first_split": True}
)

print("Default splits:", normal.splits.tolist())
print("Forced splits:", forced.splits.tolist())
print("Recorded option:", forced.metadata["force_first_split"])
print(forced.summary().to_string(index=False))

assert normal.splits.size == 0
assert forced.splits.tolist() == [1.5]
assert forced.strategy["found"].tolist() == [True]
assert forced.metadata["force_first_split"] is True
