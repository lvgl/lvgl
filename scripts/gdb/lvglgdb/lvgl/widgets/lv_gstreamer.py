"""
Auto-generated wrapper for lv_gstreamer_t.

Do not edit manually. Regenerate from the GDB script root with:
    python3 scripts/generate_all.py
"""

from .lv_image import LVImage
from ._helpers import ptr_or_none


class LVGstreamer(LVImage):
    """LVGL gstreamer widget (lv_gstreamer_t)."""

    def __init__(self, obj):
        super().__init__(obj)
        self._wv_lv_gstreamer_t = self.cast("lv_gstreamer_t", ptr=True) or self
        self._wv = self._wv_lv_gstreamer_t

    @property
    def frame(self):
        """The mapped gstreamer frame, imported. NULL when `aligned_frame` is shown"""
        return ptr_or_none(self._wv_lv_gstreamer_t.safe_field("frame"))

    @property
    def retired_frame(self):
        """The previous `frame`, destroyed once the image has left it"""
        return ptr_or_none(self._wv_lv_gstreamer_t.safe_field("retired_frame"))

    @property
    def last_buffer(self):
        return ptr_or_none(self._wv_lv_gstreamer_t.safe_field("last_buffer"))

    @property
    def last_sample(self):
        return ptr_or_none(self._wv_lv_gstreamer_t.safe_field("last_sample"))

    @property
    def pipeline(self):
        return ptr_or_none(self._wv_lv_gstreamer_t.safe_field("pipeline"))

    @property
    def audio_convert(self):
        return ptr_or_none(self._wv_lv_gstreamer_t.safe_field("audio_convert"))

    @property
    def video_convert(self):
        return ptr_or_none(self._wv_lv_gstreamer_t.safe_field("video_convert"))

    @property
    def audio_volume(self):
        return ptr_or_none(self._wv_lv_gstreamer_t.safe_field("audio_volume"))

    @property
    def aligned_frame(self):
        return ptr_or_none(self._wv_lv_gstreamer_t.safe_field("aligned_frame"))

    @property
    def color_format(self):
        return int(self._wv_lv_gstreamer_t.safe_field("color_format", 0))

    @property
    def gstreamer_timer(self):
        return ptr_or_none(self._wv_lv_gstreamer_t.safe_field("gstreamer_timer"))

    @property
    def frame_queue(self):
        return ptr_or_none(self._wv_lv_gstreamer_t.safe_field("frame_queue"))

    @property
    def is_video_info_valid(self):
        return int(self._wv_lv_gstreamer_t.safe_field("is_video_info_valid", 0))

    @property
    def is_live_source(self):
        """Frames are shown when they arrive instead of on the pipeline clock"""
        return int(self._wv_lv_gstreamer_t.safe_field("is_live_source", 0))

    @property
    def target_w(self):
        """Size to scale the frames to, read on the LVGL thread. 0: the video's size"""
        return int(self._wv_lv_gstreamer_t.safe_field("target_w", 0))

    @property
    def target_h(self):
        return int(self._wv_lv_gstreamer_t.safe_field("target_h", 0))

    def snapshot(self, include_children=False, include_styles=False):
        """Snapshot with widget-specific fields in widget_data."""
        s = super().snapshot(include_children=include_children, include_styles=include_styles)
        d = s.get('widget_data') or {}
        d["frame"] = self.frame
        d["retired_frame"] = self.retired_frame
        d["last_buffer"] = self.last_buffer
        d["last_sample"] = self.last_sample
        d["pipeline"] = self.pipeline
        d["audio_convert"] = self.audio_convert
        d["video_convert"] = self.video_convert
        d["audio_volume"] = self.audio_volume
        d["aligned_frame"] = self.aligned_frame
        d["color_format"] = self.color_format
        d["gstreamer_timer"] = self.gstreamer_timer
        d["frame_queue"] = self.frame_queue
        d["is_video_info_valid"] = self.is_video_info_valid
        d["is_live_source"] = self.is_live_source
        d["target_w"] = self.target_w
        d["target_h"] = self.target_h
        s['widget_data'] = d
        return s
