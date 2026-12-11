# Live inference accuracy test

This tool runs only the camera and AI inference path; it does not connect to
Firebase or control the sorter.

From `server/`, create `.env` from `.env.example`, set `CAM_URL` and
`INFERENCE_URL`, then run:

```bash
python accuracy_test.py --label "expected brick name"
```

The window shows the live annotated feed and current confidence scores. Put
one known brick in view and press:

- `y` when the current prediction is correct
- `n` when it is incorrect (including no detection)
- `r` to reset the counters
- `q` to quit and print the final accuracy

The expected label is optional. Without `--label`, pressing `y` accepts the
top prediction as correct, which is useful for manually reviewing detections.
The camera and inference URLs can also be supplied directly with `--camera`
and `--inference`.
