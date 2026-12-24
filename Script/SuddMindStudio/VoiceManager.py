"""SuddMind Studio | Türkçe seslendirme.

Doğrudan çalıştırma: önceki Gemini örneğini okur.
--gemini: AIManager ile yeni, genel bir mola önerisi ister.
Edge TTS çevrimiçi çalışır. Yalnızca seslendirilecek metni iletin.
"""

import argparse
import asyncio
from io import BytesIO
import os
import threading
import time

os.environ.setdefault("PYGAME_HIDE_SUPPORT_PROMPT", "1")
import edge_tts
import pygame

VOICE = "tr-TR-EmelNeural"
TEST_TEXT = (
    "Kısa bir süre uzağa bakarak gözlerini dinlendirebilirsin. "
    "Bu küçük mola sana iyi gelecektir."
)
_AUDIO_LOCK = threading.Lock()


class VoiceManager:
    def __init__(self, voice=VOICE, volume=0.65):
        self.voice = voice
        self.volume = max(0.0, min(1.0, float(volume)))
        self.last_error = ""

    async def _synthesize(self, text):
        request = edge_tts.Communicate(text, voice=self.voice, rate="-5%")
        audio = BytesIO()
        async for part in request.stream():
            if part["type"] == "audio":
                audio.write(part["data"])
        if audio.tell() == 0:
            raise ValueError("Ses verisi alınamadı")
        audio.seek(0)
        return audio

    def speak(self, text):
        """Oynatma bitene kadar bekler. Arayüzde speak_async kullanın."""
        self.last_error = ""
        if not isinstance(text, str) or not text.strip() or len(text) > 240:
            self.last_error = "Boş veya fazla uzun ses metni."
            return False
        with _AUDIO_LOCK:
            stage = "Hoparlör başlatılamadı. Windows ses çıkışını kontrol et"
            own_mixer = False
            try:
                if not pygame.mixer.get_init():
                    pygame.mixer.init()
                    own_mixer = True
                stage = (
                    "Türkçe ses üretilemedi. İnternet ve Edge TTS erişimini kontrol et"
                )
                audio = asyncio.run(
                    asyncio.wait_for(self._synthesize(text.strip()), timeout=15)
                )
                stage = (
                    "MP3 oynatılamadı. Ses çıkışını ve pygame-ce kurulumunu kontrol et"
                )
                with audio:
                    pygame.mixer.music.load(audio, "mp3")
                    try:
                        pygame.mixer.music.set_volume(self.volume)
                        pygame.mixer.music.play()
                        deadline = time.monotonic() + 45
                        while pygame.mixer.music.get_busy():
                            if time.monotonic() >= deadline:
                                raise TimeoutError("Oynatma zaman aşımı")
                            time.sleep(0.05)
                    finally:
                        pygame.mixer.music.stop()
                        pygame.mixer.music.unload()
                return True
            except Exception as exc:
                self.last_error = f"{stage} ({type(exc).__name__})."
                return False
            finally:
                if own_mixer:
                    pygame.mixer.quit()

    def speak_async(self, text, on_done=None):
        """Arayüzü bekletmez. on_done(ok, hata) arka planda çağrılır."""

        def worker():
            ok = self.speak(text)
            if on_done:
                on_done(ok, self.last_error)

        thread = threading.Thread(target=worker, name="SuddMindVoice", daemon=True)
        thread.start()
        return thread


def main():
    parser = argparse.ArgumentParser(description="SuddMind ses testi")
    parser.add_argument(
        "--gemini", action="store_true", help="Yeni bir mola metni üret"
    )
    args = parser.parse_args()
    text = TEST_TEXT
    print("SUDDMIND SES TESTİ")
    if args.gemini:
        from AIManager import AIManager

        ai = AIManager()
        try:
            result = ai.feedback_for_category("VISUAL_BREAK")
            text = result["voice"]
            print("Kaynak:", result["source"])
        finally:
            ai.close()
    else:
        print("Kaynak: Önceki Gemini örneği")
    speaker = VoiceManager()
    print("Ses:", speaker.voice)
    print("Metin:", text)
    if not speaker.speak(text):
        print("SES TESTİ: HATA")
        print(speaker.last_error)
        return 1
    print("SES TESTİ: OYNATMA TAMAMLANDI")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
