// Included in Editor. The guide describes the next trigger at the current trim.
PlaybackLoop waveLoop(const Region& region, FrameRange sourceBounds) const {
    const auto trim = sourceBounds.trimmed(val(Start), val(End));
    if (sourceMode) return PlaybackLoop::source(trim, s.loop);
    return PlaybackLoop::midi(region, trim, s.mode, s.loop);
}

String loopCaption(PlaybackLoop::Kind kind) const {
    using Kind = PlaybackLoop::Kind;
    switch (kind) {
        case Kind::sfzSustain:
            return tr("Prochaine note · boucle SFZ tenue", "Next note · SFZ sustain loop");
        case Kind::sfzContinuous:
            return tr("Prochaine note · boucle SFZ continue", "Next note · SFZ continuous loop");
        case Kind::forcedSFZ:
            return tr("Prochaine note · boucle SFZ forcée", "Next note · forced SFZ loop");
        case Kind::trim:
            return sourceMode
                ? tr("Préécoute Source · boucle de l’extrait", "Source preview · trimmed loop")
                : tr("Prochaine note · boucle de l’extrait", "Next note · trimmed loop");
        case Kind::off:
            return {};
    }
    return {};
}

void drawLoopOverlay(Graphics& g, const Region& region, FrameRange sourceBounds) {
    const auto loop = waveLoop(region, sourceBounds);
    if (!loop.active()) return;

    // The second edge is just past the last included frame, like the End handle.
    const int left = waveX(sourceBounds.proportion(loop.range.first));
    const int right = waveX(sourceBounds.proportion(loop.range.limit));
    const int width = right - left + 1;
    const int baseline = waveBox().getBottom() - 22;
    const Colour ink(0xffa8b7ff);
    fill(g, {left, baseline - 5, width, 5}, ink.withAlpha(.18f));
    fill(g, {left, baseline, width, 2}, ink);
    fill(g, {left, baseline - 6, 1, 6}, ink);
    fill(g, {right, baseline - 6, 1, 6}, ink);

    const auto caption = loopCaption(loop.kind);
    const Font font(FontOptions(16.f));
    const int labelWidth = GlyphArrangement::getStringWidthInt(font, caption) + 18;
    const int labelX = jlimit(waveX(0), waveX(1) - labelWidth, (left + right - labelWidth) / 2);
    const Box label(labelX, baseline - 31, labelWidth, 23);
    g.setColour(Colour(0xf21a2537));
    g.fillRoundedRectangle(label.toFloat(), 3.f);
    g.setColour(ink);
    g.setFont(font);
    g.drawText(caption, label, Justification::centred);
}
