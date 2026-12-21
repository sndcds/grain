class ParagraphView {
public:
    explicit ParagraphView(
        TextDocument& document,
        Paragraph& paragraph
    );

    void setMaxWidth(double max_width);

    void layout();

private:
    TextDocument* document_ = nullptr;
    Paragraph* paragraph_ = nullptr;

    double max_width_ = 0.0;

    // Cached layout data.
};