"""Minimal live-camera tool for manually measuring inference accuracy.

Controls:
  y - mark the current prediction correct
  n - mark the current prediction incorrect
  r - reset the score
  q - quit
"""

from __future__ import annotations

import argparse
import os
import time
from pathlib import Path
from threading import Lock

import cv2
import numpy as np
from dotenv import load_dotenv
from superdator_client import InferenceClient


class Result:
    def __init__(self) -> None:
        self.lock = Lock()
        self.frame: np.ndarray | None = None

    def update_frame(self, frame: np.ndarray) -> None:
        with self.lock:
            self.frame = frame

    def snapshot(self) -> np.ndarray | None:
        with self.lock:
            return self.frame


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description="Show a live camera feed and manually score AI detections."
    )
    parser.add_argument(
        "--label",
        help="Expected brick name. If omitted, the displayed top prediction is scored.",
    )
    parser.add_argument(
        "--camera",
        default=os.getenv("CAM_URL"),
        help="MJPEG camera URL (default: CAM_URL).",
    )
    parser.add_argument(
        "--inference",
        default=os.getenv("INFERENCE_URL"),
        help="Inference websocket URL (default: INFERENCE_URL).",
    )
    return parser.parse_args()


def draw_overlay(
    frame: np.ndarray,
    detections: list[dict],
    expected_label: str | None,
    correct: int,
    incorrect: int,
) -> np.ndarray:
    output = frame.copy()
    if detections:
        for detection in detections:
            name = detection.get("name", "unknown")
            confidence = float(detection.get("confidence", 0.0))
            x = int(detection.get("x", 0))
            y = int(detection.get("y", 0))
            width = int(detection.get("width", 0))
            height = int(detection.get("height", 0))
            cv2.rectangle(output, (x, y), (x + width, y + height), (0, 255, 0), 2)
            cv2.putText(
                output,
                f"{name} {confidence:.1%}",
                (x, max(y - 8, 20)),
                cv2.FONT_HERSHEY_SIMPLEX,
                0.6,
                (0, 255, 0),
                2,
            )
    else:
        cv2.putText(
            output,
            "No detection",
            (20, 35),
            cv2.FONT_HERSHEY_SIMPLEX,
            0.8,
            (0, 0, 255),
            2,
        )

    total = correct + incorrect
    accuracy = correct / total if total else 0.0
    expected = expected_label or "manual judgement"
    cv2.putText(
        output,
        f"Expected: {expected} | Correct: {correct} | Incorrect: {incorrect}",
        (20, output.shape[0] - 50),
        cv2.FONT_HERSHEY_SIMPLEX,
        0.55,
        (255, 255, 255),
        2,
    )
    cv2.putText(
        output,
        f"Accuracy: {accuracy:.1%} ({total} samples)",
        (20, output.shape[0] - 28),
        cv2.FONT_HERSHEY_SIMPLEX,
        0.55,
        (255, 255, 255),
        2,
    )
    cv2.putText(
        output,
        "y correct | n incorrect | r reset | q quit",
        (20, 25),
        cv2.FONT_HERSHEY_SIMPLEX,
        0.55,
        (255, 255, 255),
        2,
    )
    return output


def main() -> None:
    load_dotenv(Path(__file__).with_name(".env"))
    args = parse_args()
    if not args.camera:
        raise RuntimeError("Set CAM_URL in server/.env or pass --camera.")
    if not args.inference:
        raise RuntimeError("Set INFERENCE_URL in server/.env or pass --inference.")

    camera = cv2.VideoCapture(args.camera)
    if not camera.isOpened():
        raise RuntimeError(f"Unable to open camera stream: {args.camera}")

    result = Result()
    correct = 0
    incorrect = 0
    last_sent = 0.0

    def on_frame(frame: np.ndarray) -> None:
        result.update_frame(frame)

    try:
        with InferenceClient(args.inference, on_frame=on_frame) as client:
            while True:
                received, raw = camera.read()
                if not received:
                    time.sleep(0.05)
                    continue

                now = time.monotonic()
                if client.connected and now - last_sent >= 0.05:
                    client.send(raw)
                    last_sent = now

                annotated = result.snapshot()
                detections = client.latest_detections
                output = draw_overlay(
                    annotated if annotated is not None else raw,
                    detections,
                    args.label,
                    correct,
                    incorrect,
                )
                cv2.imshow("Inference accuracy test", output)

                key = cv2.waitKey(1) & 0xFF
                if key == ord("q"):
                    break
                if key == ord("r"):
                    correct = 0
                    incorrect = 0
                elif key == ord("y"):
                    if detections:
                        prediction = detections[0].get("name")
                        if args.label is None or prediction == args.label:
                            correct += 1
                        else:
                            incorrect += 1
                elif key == ord("n"):
                    incorrect += 1
    finally:
        camera.release()
        cv2.destroyAllWindows()

    total = correct + incorrect
    accuracy = correct / total if total else 0.0
    print(f"Accuracy: {accuracy:.1%} ({correct}/{total})")


if __name__ == "__main__":
    main()
