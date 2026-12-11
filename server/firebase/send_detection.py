from logger.logger import Logger
import firebase.realtime_db
import asyncio

class FirebaseDetectionSender:
    def __init__(self, rtdb: firebase.realtime_db.RealtimeDB):
        self.rtdb = rtdb
        self.logger = Logger.get()
        self.assigned_buckets = []

    async def send_detection(self, detection: dict) -> None:
        """
        Sends the detection result to Firebase Realtime Database.

        :param detection: A dictionary containing detection information.
        """
        async def await_response():
                    await self.rtdb.set("ready_for_next", False)
                    while True:
                        response = await self.rtdb.read("ready_for_next")
                        await asyncio.sleep(0.1)
                        if response:
                            break
        
        if "name" not in detection:
            self.logger.warning("Detection name is None, skipping sending to Firebase.")
            return
        
        if detection["name"] in self.assigned_buckets:
            index = self.assigned_buckets.index(detection["name"])
        elif len(self.assigned_buckets) < 5:
            self.assigned_buckets.append(detection["name"])
            index = len(self.assigned_buckets) - 1
        else:
            index = 5

        await self.rtdb.set("bucket_index", index)
        await self.rtdb.set("new_detection", True)
        await self.rtdb.set("latest_detection", detection)
        self.logger.info(f"Sent detection to Firebase at 'bucket_index': {index}")
        await await_response()
        return

    def send_skipping_flag(self, skipping: bool) -> None:
        """
        Sends a skipping flag to Firebase Realtime Database.

        :param skipping: A boolean indicating whether to skip processing.
        """
        path = "skipping"
        self.rtdb.set(path, skipping)
        #self.logger.info(f"Sent skipping flag to Firebase at '{path}': {skipping}")