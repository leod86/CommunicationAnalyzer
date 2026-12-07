#ifndef TRAFFICTEXTVIEW_H
#define TRAFFICTEXTVIEW_H

#include <QAbstractTextDocumentLayout>
#include <QColor>
#include <QElapsedTimer>
#include <QFont>
#include <QPointer>
#include <QQuickItem>
#include <QTextLayout>
#include <QTextCursor>
#include <deque>
#include <qqmlintegration.h>

class QTextDocument;
class QTimer;

/*****************************************************
类名称：TrafficTextLayout
类功能：收发记录文档的按需排版器。只记录换行宽度，文档变化时清除受影响块的排版，
        由视图在绘制前对可见块逐块排版；避免默认文档布局每次改动都排版整篇文档
*****************************************************/
class TrafficTextLayout final : public QAbstractTextDocumentLayout
{
public:
    // 创建排版器并挂到文档上。
    explicit TrafficTextLayout(QTextDocument* document);

    // 设置换行宽度，宽度变化时清除全部块的排版。
    void setWidth(qreal width);
    // 返回换行宽度。
    qreal width() const;
    // 块尚未排版时按当前宽度排版，并记录其行数。
    void ensureBlockLayout(const QTextBlock& block) const;
    // 返回块排版后的高度（未排版时先排版）。
    qreal blockHeight(const QTextBlock& block) const;

    // QAbstractTextDocumentLayout 接口：绘制由视图负责，这里只提供最小实现。
    void draw(QPainter* painter, const PaintContext& context) override;
    int hitTest(const QPointF& point, Qt::HitTestAccuracy accuracy) const override;
    int pageCount() const override;
    QSizeF documentSize() const override;
    QRectF frameBoundingRect(QTextFrame* frame) const override;
    QRectF blockBoundingRect(const QTextBlock& block) const override;

protected:
    // 文档变化时清除受影响块的排版并通知视图。
    void documentChanged(int from, int charsRemoved, int charsAdded) override;

private:
    // 释放块的排版与字形缓存，下次用到时重新排版。
    static void releaseBlockLayout(const QTextBlock& block);

    qreal _width{0.0};                              // 换行宽度（像素）
    mutable std::deque<QTextCursor> _laidOutBlocks; // 已排版块（按排版先后），用游标跟踪以便块被删除后仍安全
};

/*****************************************************
类名称：TrafficTextView
类功能：收发记录自绘视图。参照 QPlainTextEdit：按行滚动、只排版和绘制可见块，
        支持鼠标/键盘选择、复制、方向徽标与 Ctrl+滚轮缩放，内存与文档长度无关地稳定。
        文字用场景图原生字形节点渲染（与界面其他文字一样的 ClearType），每帧只为可见行建节点
*****************************************************/
class TrafficTextView : public QQuickItem
{
    Q_OBJECT
    QML_ELEMENT

    // 显示的文档（TrafficController.document）。
    Q_PROPERTY(QObject* document READ document WRITE setDocument NOTIFY documentChanged FINAL)
    // 正文字体，同步为文档默认字体。
    Q_PROPERTY(QFont font READ font WRITE setFont NOTIFY fontChanged FINAL)
    // 选中背景色。
    Q_PROPERTY(QColor selectionColor READ selectionColor WRITE setSelectionColor NOTIFY selectionColorChanged FINAL)
    // 未设置格式文字的默认颜色。
    Q_PROPERTY(QColor color READ color WRITE setColor NOTIFY colorChanged FINAL)
    // 选中文字色。
    Q_PROPERTY(QColor selectedTextColor READ selectedTextColor WRITE setSelectedTextColor
                   NOTIFY selectedTextColorChanged FINAL)
    // 四周内边距（像素）。
    Q_PROPERTY(qreal padding READ padding WRITE setPadding NOTIFY paddingChanged FINAL)
    // 全部可视行数（未排版的块按 1 行估算）。
    Q_PROPERTY(int lineCount READ lineCount NOTIFY scrollChanged FINAL)
    // 顶部可见行的序号，供滚动条读写。
    Q_PROPERTY(int firstLine READ firstLine WRITE setFirstLine NOTIFY scrollChanged FINAL)
    // 一屏可容纳的行数。
    Q_PROPERTY(int visibleLineCount READ visibleLineCount NOTIFY scrollChanged FINAL)
    // 是否已滚动到底部。
    Q_PROPERTY(bool atBottom READ atBottom NOTIFY scrollChanged FINAL)
    // 选中范围起点（字符位置）。
    Q_PROPERTY(int selectionStart READ selectionStart NOTIFY selectionChanged FINAL)
    // 选中范围终点（字符位置）。
    Q_PROPERTY(int selectionEnd READ selectionEnd NOTIFY selectionChanged FINAL)

public:
    // 创建视图，启用鼠标、悬停与键盘输入。
    explicit TrafficTextView(QQuickItem* parent = nullptr);
    // 释放视图。
    ~TrafficTextView() override;

    // 返回/设置文档。
    QObject* document() const;
    void setDocument(QObject* document);
    // 返回/设置字体。
    QFont font() const;
    void setFont(const QFont& font);
    // 返回/设置默认文字色。
    QColor color() const;
    void setColor(const QColor& color);
    // 返回/设置选中背景色。
    QColor selectionColor() const;
    void setSelectionColor(const QColor& color);
    // 返回/设置选中文字色。
    QColor selectedTextColor() const;
    void setSelectedTextColor(const QColor& color);
    // 返回/设置内边距。
    qreal padding() const;
    void setPadding(qreal padding);

    // 返回全部可视行数。
    int lineCount() const;
    // 返回/设置顶部可见行序号。
    int firstLine() const;
    void setFirstLine(int line);
    // 返回一屏可容纳行数。
    int visibleLineCount() const;
    // 返回是否在底部。
    bool atBottom() const;
    // 返回选中范围。
    int selectionStart() const;
    int selectionEnd() const;

    // 滚动到底部。
    Q_INVOKABLE void scrollToBottom();
    // 把字符位置滚动到视图中部并把光标放到该处。
    Q_INVOKABLE void locate(int position);
    // 全选。
    Q_INVOKABLE void selectAll();
    // 复制选中文字到剪贴板。
    Q_INVOKABLE void copy();

signals:
    // 文档变化信号。
    void documentChanged();
    // 字体变化信号。
    void fontChanged();
    // 默认文字色变化信号。
    void colorChanged();
    // 选中背景色变化信号。
    void selectionColorChanged();
    // 选中文字色变化信号。
    void selectedTextColorChanged();
    // 内边距变化信号。
    void paddingChanged();
    // 滚动位置或总行数变化信号。
    void scrollChanged();
    // 选中范围变化信号。
    void selectionChanged();
    // Ctrl+滚轮请求缩放，steps 为正表示放大。
    void zoomRequested(int steps);

protected:
    // 为可见行建立背景、字形与方向徽标节点。
    QSGNode* updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData* data) override;
    // 尺寸变化时更新换行宽度。
    void geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) override;
    // 帧前统一刷新行数统计与滚动状态。
    void updatePolish() override;
    // 鼠标按下：定位光标，Shift 扩展选择，三击选中整块。
    void mousePressEvent(QMouseEvent* event) override;
    // 鼠标拖动：扩展选择，出界时自动滚动。
    void mouseMoveEvent(QMouseEvent* event) override;
    // 鼠标释放：停止自动滚动。
    void mouseReleaseEvent(QMouseEvent* event) override;
    // 双击：选中单词。
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    // 滚轮：滚动或 Ctrl 缩放。
    void wheelEvent(QWheelEvent* event) override;
    // 键盘：复制、全选与滚动。
    void keyPressEvent(QKeyEvent* event) override;

private:
    // 返回排版器（文档未设置时为空）。
    TrafficTextLayout* textLayout() const;
    // 返回可绘制区域高度。
    qreal viewportHeight() const;
    // 返回正文行距，用于滚轮与自动滚动换算。
    qreal lineSpacing() const;
    // 返回点对应的字符位置。
    int positionAt(const QPointF& point) const;
    // 设置顶部块与块内行号。
    void setTop(const QTextBlock& block, int line);
    // 向下（正）或向上（负）滚动若干行。
    void scrollLines(int lines);
    // 顶部超出最大滚动位置时回退到底部位置。
    void clampTop();
    // 计算滚动到底部时的顶部块与行号。
    void bottomTop(QTextBlock* block, int* line) const;
    // 安排帧前刷新并重绘。
    void scheduleRefresh();
    // 更新选择光标并发出变化信号。
    void moveCursor(int position, bool keepAnchor);
    // 拖动选择出界时按距离自动滚动。
    void onAutoScroll();
    // 文档内容变化。
    void onContentsChanged();

    QPointer<QTextDocument> _document;   // 显示的文档
    QFont _font;                          // 正文字体
    QColor _color{QColor(Qt::black)};                              // 默认文字色
    QColor _selectionColor{QColor(QStringLiteral("#0067C0"))};     // 选中背景色
    QColor _selectedTextColor{QColor(QStringLiteral("#FFFFFF"))};  // 选中文字色
    qreal _padding{4.0};                  // 内边距

    QTextCursor _top;                     // 顶部块起点，随文档改动自动修正
    int _topLine{0};                      // 顶部块内的起始行
    QTextCursor _cursor;                  // 选择光标（anchor 与 position）

    int _lineCount{0};                    // 全部可视行数
    int _firstLine{0};                    // 顶部可见行序号
    int _visibleLineCount{0};             // 一屏可容纳行数
    bool _atBottom{true};                 // 是否在底部
    bool _pendingBottom{false};           // 尺寸变化前在底部，刷新时保持底部

    QTimer* _autoScrollTimer{nullptr};    // 拖动选择自动滚动定时器
    QPointF _dragPoint;                   // 最近一次拖动位置
    bool _selecting{false};               // 是否正在拖动选择
    QElapsedTimer _doubleClickTimer;      // 双击后计时，用于识别三击
    QPointF _doubleClickPoint;            // 双击位置
    int _wheelRemainder{0};               // 滚轮未满一格的累计角度
    int _zoomRemainder{0};                // Ctrl+滚轮未满一格的累计角度
};

#endif // TRAFFICTEXTVIEW_H
