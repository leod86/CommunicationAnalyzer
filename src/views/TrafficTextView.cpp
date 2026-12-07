#include "views/TrafficTextView.h"

#include <QClipboard>
#include <QCursor>
#include <QFontMetricsF>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QSGNode>
#include <QTextCharFormat>
#include <QTextFragment>

#include <algorithm>
#include <cmath>

#include <private/qquickitem_p.h>
#include <private/qquicktextnode_p.h>
#include <private/qsgadaptationlayer_p.h>
#include <private/qsgcontext_p.h>
#include <QRegularExpression>
#include <QStyleHints>
#include <QTextBlock>
#include <QTextDocument>
#include <QTextLayout>
#include <QTimer>
#include <QWheelEvent>

namespace
{
// 拖动选择出界时的自动滚动间隔（毫秒）与单次最多滚动行数。
constexpr int kAutoScrollInterval = 50;
constexpr int kAutoScrollMaxLines = 10;
// 方向徽标：相对 [RX]/[TX] 文字的外扩、上下收缩与圆角（像素）。
constexpr qreal kBadgeHorizontalMargin = 3.0;
constexpr qreal kBadgeVerticalInset = 1.0;
constexpr qreal kBadgeRadius = 5.0;
// 未设置换行宽度时的排版宽度，相当于不换行。
constexpr qreal kUnboundedWidth = 1.0e6;
// 保留排版结果的块数上限（远大于一屏可见块数），更早排版的块释放字形缓存。
constexpr std::size_t kMaximumLaidOutBlocks = 600;

// 记录块开头可选的时间戳与方向标签。
const QRegularExpression& directionPattern()
{
    static const QRegularExpression pattern(
        QStringLiteral("^(?:\\[\\d{2}:\\d{2}:\\d{2}\\.\\d{3}\\]\\s)?(\\[(?:RX|TX)\\])"));
    return pattern;
}

/*****************************************************
函数名称：QTextCharFormat fragmentFormatAt(const QTextBlock& block, int position)
入口参数：block为文本块，position为文档字符位置
出口参数：该位置所在片段的字符格式，找不到时为空格式
函数功能：取文档片段上的字符格式（颜色、背景），供分段着色
*****************************************************/
QTextCharFormat fragmentFormatAt(const QTextBlock& block, int position)
{
    for (QTextBlock::iterator it = block.begin(); !it.atEnd(); ++it)
    {
        const QTextFragment fragment = it.fragment();
        if (position >= fragment.position() && position < fragment.position() + fragment.length())
        {
            return fragment.charFormat();
        }
    }
    return {};
}
} // namespace

/*****************************************************
函数名称：TrafficTextLayout::TrafficTextLayout(QTextDocument* document)
入口参数：document为要排版的文档
出口参数：无
函数功能：创建按需排版器
*****************************************************/
TrafficTextLayout::TrafficTextLayout(QTextDocument* document)
    : QAbstractTextDocumentLayout(document)
{
}

/*****************************************************
函数名称：void TrafficTextLayout::setWidth(qreal width)
入口参数：width为换行宽度（像素）
出口参数：无
函数功能：宽度变化时清除全部块的排版，绘制时再按新宽度逐块排版
*****************************************************/
void TrafficTextLayout::setWidth(qreal width)
{
    if (qFuzzyCompare(_width, width))
    {
        return;
    }

    _width = width;
    for (QTextBlock block = document()->begin(); block.isValid(); block = block.next())
    {
        releaseBlockLayout(block);
    }
    _laidOutBlocks.clear();
    emit update();
}

/*****************************************************
函数名称：qreal TrafficTextLayout::width() const
入口参数：无
出口参数：换行宽度
函数功能：返回换行宽度
*****************************************************/
qreal TrafficTextLayout::width() const
{
    return _width;
}

/*****************************************************
函数名称：void TrafficTextLayout::ensureBlockLayout(const QTextBlock& block) const
入口参数：block为文本块
出口参数：无
函数功能：块尚未排版时按当前宽度断行排版，并把行数记到块上供滚动条估算
*****************************************************/
void TrafficTextLayout::ensureBlockLayout(const QTextBlock& block) const
{
    QTextLayout* layout = block.layout();
    if (layout == nullptr || layout->lineCount() > 0)
    {
        return;
    }

    QTextOption option = document()->defaultTextOption();
    option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    layout->setTextOption(option);

    const qreal lineWidth = _width > 0.0 ? _width : kUnboundedWidth;
    qreal y = 0.0;
    layout->beginLayout();
    while (true)
    {
        QTextLine line = layout->createLine();
        if (!line.isValid())
        {
            break;
        }
        line.setLeadingIncluded(true);
        line.setLineWidth(lineWidth);
        line.setPosition(QPointF(0.0, y));
        y += line.height();
    }
    layout->endLayout();

    QTextBlock counted = block;
    counted.setLineCount(qMax(1, layout->lineCount()));

    // 只保留最近排版的若干块，较早的（已滚出视野）释放字形缓存，内存不随文档长度增长。
    _laidOutBlocks.emplace_back(block);
    while (_laidOutBlocks.size() > kMaximumLaidOutBlocks)
    {
        const QTextBlock oldest = _laidOutBlocks.front().block();
        _laidOutBlocks.pop_front();
        if (oldest.isValid() && oldest != block)
        {
            releaseBlockLayout(oldest);
        }
    }
}

/*****************************************************
函数名称：void TrafficTextLayout::releaseBlockLayout(const QTextBlock& block)
入口参数：block为文本块
出口参数：无
函数功能：清除块的断行与字形缓存（重设文本会让排版引擎丢弃已整形数据）
*****************************************************/
void TrafficTextLayout::releaseBlockLayout(const QTextBlock& block)
{
    QTextLayout* layout = block.layout();
    if (layout == nullptr || layout->lineCount() == 0)
    {
        return;
    }
    layout->clearLayout();
    layout->setText(block.text());
}

/*****************************************************
函数名称：qreal TrafficTextLayout::blockHeight(const QTextBlock& block) const
入口参数：block为文本块
出口参数：块高度（像素）
函数功能：返回块排版后的高度，未排版时先排版
*****************************************************/
qreal TrafficTextLayout::blockHeight(const QTextBlock& block) const
{
    ensureBlockLayout(block);
    const QTextLayout* layout = block.layout();
    if (layout == nullptr || layout->lineCount() == 0)
    {
        return 0.0;
    }

    const QTextLine last = layout->lineAt(layout->lineCount() - 1);
    return last.y() + last.height();
}

/*****************************************************
函数名称：void TrafficTextLayout::draw(QPainter* painter, const PaintContext& context)
入口参数：painter为画笔，context为绘制上下文
出口参数：无
函数功能：绘制由 TrafficTextView 负责，这里不做任何事
*****************************************************/
void TrafficTextLayout::draw(QPainter* painter, const PaintContext& context)
{
    Q_UNUSED(painter)
    Q_UNUSED(context)
}

/*****************************************************
函数名称：int TrafficTextLayout::hitTest(const QPointF& point, Qt::HitTestAccuracy accuracy) const
入口参数：point为坐标，accuracy为精度
出口参数：-1
函数功能：命中测试由 TrafficTextView 负责，这里返回无效位置
*****************************************************/
int TrafficTextLayout::hitTest(const QPointF& point, Qt::HitTestAccuracy accuracy) const
{
    Q_UNUSED(point)
    Q_UNUSED(accuracy)
    return -1;
}

/*****************************************************
函数名称：int TrafficTextLayout::pageCount() const
入口参数：无
出口参数：1
函数功能：记录区不分页
*****************************************************/
int TrafficTextLayout::pageCount() const
{
    return 1;
}

/*****************************************************
函数名称：QSizeF TrafficTextLayout::documentSize() const
入口参数：无
出口参数：宽为换行宽度、高为块数的估算尺寸
函数功能：不排版整篇文档，只给出估算尺寸
*****************************************************/
QSizeF TrafficTextLayout::documentSize() const
{
    return QSizeF(_width, document()->blockCount());
}

/*****************************************************
函数名称：QRectF TrafficTextLayout::frameBoundingRect(QTextFrame* frame) const
入口参数：frame为文本框架
出口参数：空矩形
函数功能：记录区不使用框架
*****************************************************/
QRectF TrafficTextLayout::frameBoundingRect(QTextFrame* frame) const
{
    Q_UNUSED(frame)
    return QRectF();
}

/*****************************************************
函数名称：QRectF TrafficTextLayout::blockBoundingRect(const QTextBlock& block) const
入口参数：block为文本块
出口参数：块的排版尺寸（不含文档内位置）
函数功能：确保块已排版并返回尺寸；QTextCursor 按单词移动时会调用它
*****************************************************/
QRectF TrafficTextLayout::blockBoundingRect(const QTextBlock& block) const
{
    return QRectF(0.0, 0.0, _width, blockHeight(block));
}

/*****************************************************
函数名称：void TrafficTextLayout::documentChanged(int from, int charsRemoved, int charsAdded)
入口参数：from为变化起点，charsRemoved为删除字符数，charsAdded为新增字符数
出口参数：无
函数功能：清除受影响块的排版并通知视图刷新
*****************************************************/
void TrafficTextLayout::documentChanged(int from, int charsRemoved, int charsAdded)
{
    Q_UNUSED(charsRemoved)
    QTextDocument* textDocument = document();
    QTextBlock block = textDocument->findBlock(from);
    const QTextBlock last = textDocument->findBlock(from + charsAdded);
    for (; block.isValid(); block = block.next())
    {
        block.layout()->clearLayout();
        if (block == last)
        {
            break;
        }
    }
    emit update();
}

/*****************************************************
函数名称：TrafficTextView::TrafficTextView(QQuickItem* parent)
入口参数：parent为父项
出口参数：无
函数功能：创建视图，接收左键、滚轮与键盘输入
*****************************************************/
TrafficTextView::TrafficTextView(QQuickItem* parent)
    : QQuickItem(parent)
{
    setFlag(ItemHasContents, true);
    setAcceptedMouseButtons(Qt::LeftButton);
    setActiveFocusOnTab(true);
    setCursor(Qt::IBeamCursor);

    _autoScrollTimer = new QTimer(this);
    _autoScrollTimer->setInterval(kAutoScrollInterval);
    connect(_autoScrollTimer, &QTimer::timeout, this, &TrafficTextView::onAutoScroll);
}

/*****************************************************
函数名称：TrafficTextView::~TrafficTextView()
入口参数：无
出口参数：无
函数功能：释放视图；排版器归文档所有，不在这里释放
*****************************************************/
TrafficTextView::~TrafficTextView() = default;

/*****************************************************
函数名称：QObject* TrafficTextView::document() const
入口参数：无
出口参数：显示的文档
函数功能：返回显示的文档
*****************************************************/
QObject* TrafficTextView::document() const
{
    return _document.data();
}

/*****************************************************
函数名称：void TrafficTextView::setDocument(QObject* document)
入口参数：document为 QTextDocument
出口参数：无
函数功能：换成按需排版器，同步字体与宽度，顶部与选择光标重置到开头
*****************************************************/
void TrafficTextView::setDocument(QObject* document)
{
    auto* textDocument = qobject_cast<QTextDocument*>(document);
    if (textDocument == _document)
    {
        return;
    }

    if (_document != nullptr)
    {
        disconnect(_document, nullptr, this, nullptr);
        if (TrafficTextLayout* layout = textLayout())
        {
            disconnect(layout, nullptr, this, nullptr);
        }
    }

    _document = textDocument;
    _top = QTextCursor();
    _cursor = QTextCursor();
    _topLine = 0;
    if (_document != nullptr)
    {
        auto* layout = new TrafficTextLayout(_document);
        _document->setDocumentLayout(layout);
        connect(layout, &QAbstractTextDocumentLayout::update, this, &TrafficTextView::onContentsChanged);
        _document->setDefaultFont(_font);
        layout->setWidth(qMax(1.0, width() - 2.0 * _padding));
        _top = QTextCursor(_document);
        _cursor = QTextCursor(_document);
    }

    emit documentChanged();
    emit selectionChanged();
    scheduleRefresh();
}

/*****************************************************
函数名称：QFont TrafficTextView::font() const
入口参数：无
出口参数：正文字体
函数功能：返回正文字体
*****************************************************/
QFont TrafficTextView::font() const
{
    return _font;
}

/*****************************************************
函数名称：void TrafficTextView::setFont(const QFont& font)
入口参数：font为正文字体
出口参数：无
函数功能：设置字体并同步为文档默认字体，全部块重新排版
*****************************************************/
void TrafficTextView::setFont(const QFont& font)
{
    if (_font == font)
    {
        return;
    }

    _font = font;
    if (_document != nullptr)
    {
        _document->setDefaultFont(_font);
    }
    emit fontChanged();
    scheduleRefresh();
}

/*****************************************************
函数名称：QColor TrafficTextView::color() const
入口参数：无
出口参数：默认文字色
函数功能：返回未设置格式文字的默认颜色
*****************************************************/
QColor TrafficTextView::color() const
{
    return _color;
}

/*****************************************************
函数名称：void TrafficTextView::setColor(const QColor& color)
入口参数：color为默认文字色
出口参数：无
函数功能：设置默认文字色并重绘
*****************************************************/
void TrafficTextView::setColor(const QColor& color)
{
    if (_color == color)
    {
        return;
    }

    _color = color;
    emit colorChanged();
    update();
}

/*****************************************************
函数名称：QColor TrafficTextView::selectionColor() const
入口参数：无
出口参数：选中背景色
函数功能：返回选中背景色
*****************************************************/
QColor TrafficTextView::selectionColor() const
{
    return _selectionColor;
}

/*****************************************************
函数名称：void TrafficTextView::setSelectionColor(const QColor& color)
入口参数：color为选中背景色
出口参数：无
函数功能：设置选中背景色并重绘
*****************************************************/
void TrafficTextView::setSelectionColor(const QColor& color)
{
    if (_selectionColor == color)
    {
        return;
    }

    _selectionColor = color;
    emit selectionColorChanged();
    update();
}

/*****************************************************
函数名称：QColor TrafficTextView::selectedTextColor() const
入口参数：无
出口参数：选中文字色
函数功能：返回选中文字色
*****************************************************/
QColor TrafficTextView::selectedTextColor() const
{
    return _selectedTextColor;
}

/*****************************************************
函数名称：void TrafficTextView::setSelectedTextColor(const QColor& color)
入口参数：color为选中文字色
出口参数：无
函数功能：设置选中文字色并重绘
*****************************************************/
void TrafficTextView::setSelectedTextColor(const QColor& color)
{
    if (_selectedTextColor == color)
    {
        return;
    }

    _selectedTextColor = color;
    emit selectedTextColorChanged();
    update();
}

/*****************************************************
函数名称：qreal TrafficTextView::padding() const
入口参数：无
出口参数：内边距
函数功能：返回内边距
*****************************************************/
qreal TrafficTextView::padding() const
{
    return _padding;
}

/*****************************************************
函数名称：void TrafficTextView::setPadding(qreal padding)
入口参数：padding为内边距（像素）
出口参数：无
函数功能：设置内边距并按新可用宽度重新排版
*****************************************************/
void TrafficTextView::setPadding(qreal padding)
{
    if (qFuzzyCompare(_padding, padding))
    {
        return;
    }

    _padding = padding;
    if (TrafficTextLayout* layout = textLayout())
    {
        layout->setWidth(qMax(1.0, width() - 2.0 * _padding));
    }
    emit paddingChanged();
    scheduleRefresh();
}

/*****************************************************
函数名称：int TrafficTextView::lineCount() const
入口参数：无
出口参数：全部可视行数
函数功能：返回全部可视行数（未排版的块按 1 行估算）
*****************************************************/
int TrafficTextView::lineCount() const
{
    return _lineCount;
}

/*****************************************************
函数名称：int TrafficTextView::firstLine() const
入口参数：无
出口参数：顶部可见行序号
函数功能：返回顶部可见行序号
*****************************************************/
int TrafficTextView::firstLine() const
{
    return _firstLine;
}

/*****************************************************
函数名称：void TrafficTextView::setFirstLine(int line)
入口参数：line为目标顶部行序号
出口参数：无
函数功能：按各块记录的行数找到目标块，滚动到该行（滚动条拖动时调用）
*****************************************************/
void TrafficTextView::setFirstLine(int line)
{
    TrafficTextLayout* layout = textLayout();
    if (layout == nullptr)
    {
        return;
    }

    int remaining = qMax(0, line);
    QTextBlock block = _document->begin();
    while (block.isValid())
    {
        const int count = qMax(1, block.lineCount());
        if (remaining < count || !block.next().isValid())
        {
            break;
        }
        remaining -= count;
        block = block.next();
    }

    layout->ensureBlockLayout(block);
    setTop(block, qMin(remaining, qMax(0, block.layout()->lineCount() - 1)));
    clampTop();
    scheduleRefresh();
}

/*****************************************************
函数名称：int TrafficTextView::visibleLineCount() const
入口参数：无
出口参数：一屏可容纳行数
函数功能：返回当前一屏完整可见的行数
*****************************************************/
int TrafficTextView::visibleLineCount() const
{
    return _visibleLineCount;
}

/*****************************************************
函数名称：bool TrafficTextView::atBottom() const
入口参数：无
出口参数：是否在底部
函数功能：返回最后一行是否已可见
*****************************************************/
bool TrafficTextView::atBottom() const
{
    return _atBottom;
}

/*****************************************************
函数名称：int TrafficTextView::selectionStart() const
入口参数：无
出口参数：选中起点
函数功能：返回选中范围起点
*****************************************************/
int TrafficTextView::selectionStart() const
{
    return _cursor.isNull() ? 0 : _cursor.selectionStart();
}

/*****************************************************
函数名称：int TrafficTextView::selectionEnd() const
入口参数：无
出口参数：选中终点
函数功能：返回选中范围终点
*****************************************************/
int TrafficTextView::selectionEnd() const
{
    return _cursor.isNull() ? 0 : _cursor.selectionEnd();
}

/*****************************************************
函数名称：void TrafficTextView::scrollToBottom()
入口参数：无
出口参数：无
函数功能：从末尾向上排版到一屏高度，把顶部设到该处
*****************************************************/
void TrafficTextView::scrollToBottom()
{
    if (textLayout() == nullptr)
    {
        return;
    }

    QTextBlock block;
    int line = 0;
    bottomTop(&block, &line);
    setTop(block, line);
    scheduleRefresh();
}

/*****************************************************
函数名称：void TrafficTextView::locate(int position)
入口参数：position为字符位置
出口参数：无
函数功能：把位置所在行滚动到视图中部，并把光标放到该处
*****************************************************/
void TrafficTextView::locate(int position)
{
    TrafficTextLayout* layout = textLayout();
    if (layout == nullptr)
    {
        return;
    }

    const QTextBlock block = _document->findBlock(position);
    if (!block.isValid())
    {
        return;
    }

    layout->ensureBlockLayout(block);
    const QTextLine line = block.layout()->lineForTextPosition(position - block.position());
    setTop(block, line.isValid() ? line.lineNumber() : 0);
    const int halfScreen = static_cast<int>(viewportHeight() / lineSpacing() / 2.0);
    scrollLines(-halfScreen);
    moveCursor(position, false);
}

/*****************************************************
函数名称：void TrafficTextView::selectAll()
入口参数：无
出口参数：无
函数功能：选中整篇文档
*****************************************************/
void TrafficTextView::selectAll()
{
    if (_document == nullptr)
    {
        return;
    }

    _cursor.setPosition(0);
    _cursor.movePosition(QTextCursor::End, QTextCursor::KeepAnchor);
    emit selectionChanged();
    update();
}

/*****************************************************
函数名称：void TrafficTextView::copy()
入口参数：无
出口参数：无
函数功能：把选中文字（段落分隔换成换行）复制到剪贴板
*****************************************************/
void TrafficTextView::copy()
{
    if (_cursor.isNull() || !_cursor.hasSelection())
    {
        return;
    }

    QString text = _cursor.selectedText();
    text.replace(QChar::ParagraphSeparator, QLatin1Char('\n'));
    text.replace(QChar::LineSeparator, QLatin1Char('\n'));
    QGuiApplication::clipboard()->setText(text);
}

/*****************************************************
函数名称：QSGNode* TrafficTextView::updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData* data)
入口参数：oldNode为上一帧的节点，data为更新数据
出口参数：本帧的根节点
函数功能：只为可见行重建节点：按片段格式、搜索高亮与选中区分段，先画背景再加原生字形，
          最后叠加方向徽标；文字走场景图原生渲染，与界面其他文字一样清晰
*****************************************************/
QSGNode* TrafficTextView::updatePaintNode(QSGNode* oldNode, UpdatePaintNodeData* data)
{
    Q_UNUSED(data)
    // 节点只覆盖可见行，数量很少，每帧整体重建即可，旧节点连同字形一起释放。
    delete oldNode;

    TrafficTextLayout* layout = textLayout();
    QTextBlock block = _top.block();
    if (layout == nullptr || !block.isValid())
    {
        return nullptr;
    }

    QSGContext* sceneGraph = QQuickItemPrivate::get(this)->sceneGraphContext();
    auto* root = new QSGNode;
    auto* textNode = new QQuickTextNode(this);
    textNode->setUseNativeRenderer(true);
    auto* badgeNode = new QSGNode;
    auto* labelNode = new QQuickTextNode(this);
    labelNode->setUseNativeRenderer(true);
    root->appendChildNode(textNode);
    root->appendChildNode(badgeNode);
    root->appendChildNode(labelNode);

    const int start = selectionStart();
    const int end = selectionEnd();
    QFont badgeFont = _document->defaultFont();
    badgeFont.setBold(true);

    layout->ensureBlockLayout(block);
    qreal y = _padding;
    int firstLine = 0;
    if (_topLine < block.layout()->lineCount())
    {
        firstLine = _topLine;
        y -= block.layout()->lineAt(_topLine).y();
    }

    for (; block.isValid() && y < height(); block = block.next())
    {
        const qreal blockHeight = layout->blockHeight(block);
        QTextLayout* textLayout = block.layout();
        const QPointF origin(_padding, std::round(y));
        const int blockStart = block.position();
        const QList<QTextLayout::FormatRange> extraFormats = textLayout->formats();
        const int selectionFrom = qMax(start, blockStart) - blockStart;
        const int selectionTo = qMin(end, blockStart + block.length()) - blockStart;

        // 分段边界：文档片段、高亮格式与选中区的起止位置（块内偏移）。
        QList<int> cuts;
        for (QTextBlock::iterator it = block.begin(); !it.atEnd(); ++it)
        {
            const QTextFragment fragment = it.fragment();
            cuts << fragment.position() - blockStart << fragment.position() - blockStart + fragment.length();
        }
        for (const QTextLayout::FormatRange& range : extraFormats)
        {
            cuts << range.start << range.start + range.length;
        }
        if (selectionTo > selectionFrom)
        {
            cuts << selectionFrom << selectionTo;
        }

        int lastVisibleLine = -1;
        for (int index = firstLine; index < textLayout->lineCount(); ++index)
        {
            const QTextLine line = textLayout->lineAt(index);
            if (origin.y() + line.y() >= height())
            {
                break;
            }
            lastVisibleLine = index;

            const int lineStart = line.textStart();
            const int lineEnd = lineStart + line.textLength();
            QList<int> points{lineStart, lineEnd};
            for (const int cut : std::as_const(cuts))
            {
                if (cut > lineStart && cut < lineEnd)
                {
                    points << cut;
                }
            }
            std::sort(points.begin(), points.end());
            points.erase(std::unique(points.begin(), points.end()), points.end());

            // 每段的前景/背景：片段格式为底，高亮格式覆盖其上，选中区最后覆盖。
            struct Segment
            {
                int from;
                int to;
                QColor foreground;
                QColor background;
            };
            QList<Segment> segments;
            for (qsizetype point = 0; point + 1 < points.size(); ++point)
            {
                Segment segment{points.at(point), points.at(point + 1), _color, QColor()};
                const QTextCharFormat format = fragmentFormatAt(block, blockStart + segment.from);
                if (format.hasProperty(QTextFormat::ForegroundBrush))
                {
                    segment.foreground = format.foreground().color();
                }
                if (format.hasProperty(QTextFormat::BackgroundBrush))
                {
                    segment.background = format.background().color();
                }
                for (const QTextLayout::FormatRange& range : extraFormats)
                {
                    if (segment.from >= range.start && segment.from < range.start + range.length)
                    {
                        if (range.format.hasProperty(QTextFormat::ForegroundBrush))
                        {
                            segment.foreground = range.format.foreground().color();
                        }
                        if (range.format.hasProperty(QTextFormat::BackgroundBrush))
                        {
                            segment.background = range.format.background().color();
                        }
                    }
                }
                if (selectionTo > selectionFrom && segment.from >= selectionFrom && segment.to <= selectionTo)
                {
                    segment.foreground = _selectedTextColor;
                    segment.background = _selectionColor;
                }
                segments.append(segment);
            }

            // 先画整行的背景，再加字形，避免后一段背景盖住前一段的字。
            for (const Segment& segment : std::as_const(segments))
            {
                if (segment.background.isValid() && segment.background.alpha() > 0)
                {
                    const qreal left = line.cursorToX(segment.from);
                    const qreal right = line.cursorToX(segment.to);
                    textNode->addRectangleNode(QRectF(origin.x() + left, origin.y() + line.y(),
                                                      right - left, line.height()),
                                               segment.background);
                }
            }
            for (const Segment& segment : std::as_const(segments))
            {
                const QList<QGlyphRun> runs = line.glyphRuns(segment.from, segment.to - segment.from);
                for (const QGlyphRun& run : runs)
                {
                    textNode->addGlyphs(origin, run, segment.foreground);
                }
            }
        }

        // 方向徽标：覆盖在 [RX]/[TX] 文字上的圆角底色与白色粗体标签（RX 绿、TX 蓝）。
        const QRegularExpressionMatch match = directionPattern().match(block.text());
        if (match.hasMatch())
        {
            const int tagStart = match.capturedStart(1);
            const int tagEnd = match.capturedEnd(1);
            const QTextLine line = textLayout->lineForTextPosition(tagStart);
            if (line.isValid() && line.lineNumber() >= firstLine && line.lineNumber() <= lastVisibleLine)
            {
                const qreal left = line.cursorToX(tagStart);
                const qreal right = line.cursorToX(tagEnd);
                const QRectF badge(origin.x() + left - kBadgeHorizontalMargin,
                                   origin.y() + line.y() + kBadgeVerticalInset,
                                   right - left + 2.0 * kBadgeHorizontalMargin,
                                   line.height() - 2.0 * kBadgeVerticalInset);
                const bool received = match.capturedView(1) == QLatin1String("[RX]");
                QSGInternalRectangleNode* rectangle = sceneGraph->createInternalRectangleNode();
                rectangle->setRect(badge);
                rectangle->setColor(QColor(received ? QStringLiteral("#15803D") : QStringLiteral("#1D4ED8")));
                rectangle->setRadius(kBadgeRadius);
                rectangle->setAntialiasing(true);
                rectangle->update();
                badgeNode->appendChildNode(rectangle);

                QTextLayout label(match.captured(1), badgeFont);
                label.beginLayout();
                QTextLine labelLine = label.createLine();
                labelLine.setLeadingIncluded(true);
                label.endLayout();
                const QPointF labelPosition(std::round(badge.center().x() - labelLine.naturalTextWidth() / 2.0),
                                            std::round(badge.center().y() - labelLine.height() / 2.0));
                labelNode->addTextLayout(labelPosition, &label, Qt::white);
            }
        }

        y += blockHeight;
        firstLine = 0;
    }

    return root;
}

/*****************************************************
函数名称：void TrafficTextView::geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry)
入口参数：newGeometry为新几何，oldGeometry为旧几何
出口参数：无
函数功能：宽度变化时按新宽度重新排版；原先在底部时刷新后保持底部
*****************************************************/
void TrafficTextView::geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry)
{
    QQuickItem::geometryChange(newGeometry, oldGeometry);
    if (newGeometry.size() == oldGeometry.size())
    {
        return;
    }

    if (_atBottom)
    {
        _pendingBottom = true;
    }
    if (TrafficTextLayout* layout = textLayout())
    {
        layout->setWidth(qMax(1.0, newGeometry.width() - 2.0 * _padding));
    }
    scheduleRefresh();
}

/*****************************************************
函数名称：void TrafficTextView::updatePolish()
入口参数：无
出口参数：无
函数功能：修正顶部位置，统计总行数、顶部行序号、一屏行数与是否在底部
*****************************************************/
void TrafficTextView::updatePolish()
{
    int total = 0;
    int first = 0;
    int visible = 0;
    bool bottom = true;

    TrafficTextLayout* layout = textLayout();
    if (layout != nullptr)
    {
        if (_pendingBottom)
        {
            _pendingBottom = false;
            QTextBlock block;
            int line = 0;
            bottomTop(&block, &line);
            setTop(block, line);
        }
        else
        {
            clampTop();
        }

        const QTextBlock topBlock = _top.block();
        for (QTextBlock block = _document->begin(); block.isValid(); block = block.next())
        {
            if (block == topBlock)
            {
                first = total + _topLine;
            }
            total += qMax(1, block.lineCount());
        }

        const qreal available = viewportHeight();
        qreal y = 0.0;
        int startLine = _topLine;
        for (QTextBlock block = topBlock; block.isValid() && bottom; block = block.next())
        {
            layout->ensureBlockLayout(block);
            const QTextLayout* textLayout = block.layout();
            for (int index = startLine; index < textLayout->lineCount(); ++index)
            {
                y += textLayout->lineAt(index).height();
                if (y > available + 0.5)
                {
                    bottom = false;
                    break;
                }
                ++visible;
            }
            startLine = 0;
        }
        total = qMax(total, first + visible);
    }

    if (total != _lineCount || first != _firstLine || visible != _visibleLineCount || bottom != _atBottom)
    {
        _lineCount = total;
        _firstLine = first;
        _visibleLineCount = visible;
        _atBottom = bottom;
        emit scrollChanged();
    }
}

/*****************************************************
函数名称：void TrafficTextView::mousePressEvent(QMouseEvent* event)
入口参数：event为鼠标事件
出口参数：无
函数功能：左键定位光标（Shift 扩展选择），双击后的第三击选中整块
*****************************************************/
void TrafficTextView::mousePressEvent(QMouseEvent* event)
{
    if (_document == nullptr || event->button() != Qt::LeftButton)
    {
        event->ignore();
        return;
    }

    forceActiveFocus(Qt::MouseFocusReason);
    const QPointF point = event->position();
    const bool tripleClick = _doubleClickTimer.isValid()
        && _doubleClickTimer.elapsed() < QGuiApplication::styleHints()->mouseDoubleClickInterval()
        && (point - _doubleClickPoint).manhattanLength() < QGuiApplication::styleHints()->startDragDistance();
    _doubleClickTimer.invalidate();

    if (tripleClick)
    {
        const QTextBlock block = _document->findBlock(positionAt(point));
        _cursor.setPosition(block.position());
        _cursor.setPosition(qMin(block.position() + block.length(), _document->characterCount() - 1),
                            QTextCursor::KeepAnchor);
        emit selectionChanged();
        update();
        event->accept();
        return;
    }

    moveCursor(positionAt(point), event->modifiers().testFlag(Qt::ShiftModifier));
    _selecting = true;
    _dragPoint = point;
    event->accept();
}

/*****************************************************
函数名称：void TrafficTextView::mouseMoveEvent(QMouseEvent* event)
入口参数：event为鼠标事件
出口参数：无
函数功能：拖动时扩展选择，指针移出上下边界时启动自动滚动
*****************************************************/
void TrafficTextView::mouseMoveEvent(QMouseEvent* event)
{
    if (!_selecting)
    {
        event->ignore();
        return;
    }

    _dragPoint = event->position();
    if (_dragPoint.y() < 0.0 || _dragPoint.y() > height())
    {
        if (!_autoScrollTimer->isActive())
        {
            _autoScrollTimer->start();
        }
    }
    else
    {
        _autoScrollTimer->stop();
    }

    const QPointF clamped(_dragPoint.x(), qBound(0.0, _dragPoint.y(), height()));
    moveCursor(positionAt(clamped), true);
    event->accept();
}

/*****************************************************
函数名称：void TrafficTextView::mouseReleaseEvent(QMouseEvent* event)
入口参数：event为鼠标事件
出口参数：无
函数功能：结束拖动选择并停止自动滚动
*****************************************************/
void TrafficTextView::mouseReleaseEvent(QMouseEvent* event)
{
    _selecting = false;
    _autoScrollTimer->stop();
    event->accept();
}

/*****************************************************
函数名称：void TrafficTextView::mouseDoubleClickEvent(QMouseEvent* event)
入口参数：event为鼠标事件
出口参数：无
函数功能：双击选中单词，并开始计时识别三击
*****************************************************/
void TrafficTextView::mouseDoubleClickEvent(QMouseEvent* event)
{
    if (_document == nullptr || event->button() != Qt::LeftButton)
    {
        event->ignore();
        return;
    }

    QTextCursor word(_document);
    word.setPosition(positionAt(event->position()));
    word.select(QTextCursor::WordUnderCursor);
    if (word.hasSelection())
    {
        _cursor.setPosition(word.selectionStart());
        _cursor.setPosition(word.selectionEnd(), QTextCursor::KeepAnchor);
        emit selectionChanged();
        update();
    }

    _selecting = false;
    _doubleClickTimer.start();
    _doubleClickPoint = event->position();
    event->accept();
}

/*****************************************************
函数名称：void TrafficTextView::wheelEvent(QWheelEvent* event)
入口参数：event为滚轮事件
出口参数：无
函数功能：Ctrl+滚轮按格请求缩放，普通滚轮按系统设置的行数滚动
*****************************************************/
void TrafficTextView::wheelEvent(QWheelEvent* event)
{
    const int angle = event->angleDelta().y();
    if (event->modifiers().testFlag(Qt::ControlModifier))
    {
        _zoomRemainder += angle;
        const int steps = _zoomRemainder / 120;
        if (steps != 0)
        {
            _zoomRemainder -= steps * 120;
            emit zoomRequested(steps);
        }
        event->accept();
        return;
    }

    const int perLine = qMax(1, 120 / qMax(1, QGuiApplication::styleHints()->wheelScrollLines()));
    _wheelRemainder += angle;
    const int lines = -_wheelRemainder / perLine;
    _wheelRemainder += lines * perLine;
    if (lines != 0)
    {
        scrollLines(lines);
    }
    event->accept();
}

/*****************************************************
函数名称：void TrafficTextView::keyPressEvent(QKeyEvent* event)
入口参数：event为按键事件
出口参数：无
函数功能：Ctrl+C 复制、Ctrl+A 全选，方向键/翻页键/Ctrl+Home/End 滚动
*****************************************************/
void TrafficTextView::keyPressEvent(QKeyEvent* event)
{
    if (event->matches(QKeySequence::Copy))
    {
        copy();
    }
    else if (event->matches(QKeySequence::SelectAll))
    {
        selectAll();
    }
    else if (event->key() == Qt::Key_Up)
    {
        scrollLines(-1);
    }
    else if (event->key() == Qt::Key_Down)
    {
        scrollLines(1);
    }
    else if (event->key() == Qt::Key_PageUp)
    {
        scrollLines(-qMax(1, _visibleLineCount - 1));
    }
    else if (event->key() == Qt::Key_PageDown)
    {
        scrollLines(qMax(1, _visibleLineCount - 1));
    }
    else if (event->key() == Qt::Key_Home && event->modifiers().testFlag(Qt::ControlModifier))
    {
        setFirstLine(0);
    }
    else if (event->key() == Qt::Key_End && event->modifiers().testFlag(Qt::ControlModifier))
    {
        scrollToBottom();
    }
    else
    {
        event->ignore();
        return;
    }
    event->accept();
}

/*****************************************************
函数名称：TrafficTextLayout* TrafficTextView::textLayout() const
入口参数：无
出口参数：排版器，文档未设置时为空
函数功能：返回文档上安装的按需排版器
*****************************************************/
TrafficTextLayout* TrafficTextView::textLayout() const
{
    if (_document == nullptr)
    {
        return nullptr;
    }
    // 排版器由 setDocument 安装，文档不会再换回默认布局，这里直接转换。
    return static_cast<TrafficTextLayout*>(_document->documentLayout());
}

/*****************************************************
函数名称：qreal TrafficTextView::viewportHeight() const
入口参数：无
出口参数：可绘制高度
函数功能：返回扣除上下内边距后的高度
*****************************************************/
qreal TrafficTextView::viewportHeight() const
{
    return qMax(1.0, height() - 2.0 * _padding);
}

/*****************************************************
函数名称：qreal TrafficTextView::lineSpacing() const
入口参数：无
出口参数：行距（像素）
函数功能：返回正文字体的行距
*****************************************************/
qreal TrafficTextView::lineSpacing() const
{
    const QFont font = _document != nullptr ? _document->defaultFont() : _font;
    return qMax(1.0, QFontMetricsF(font).lineSpacing());
}

/*****************************************************
函数名称：int TrafficTextView::positionAt(const QPointF& point) const
入口参数：point为视图坐标
出口参数：字符位置
函数功能：从顶部块起逐块逐行查找点所在行，再按横坐标换算字符位置
*****************************************************/
int TrafficTextView::positionAt(const QPointF& point) const
{
    TrafficTextLayout* layout = textLayout();
    if (layout == nullptr)
    {
        return 0;
    }

    QTextBlock block = _top.block();
    layout->ensureBlockLayout(block);
    qreal y = _padding;
    if (_topLine < block.layout()->lineCount())
    {
        y -= block.layout()->lineAt(_topLine).y();
    }

    for (; block.isValid(); block = block.next())
    {
        const qreal blockHeight = layout->blockHeight(block);
        const bool lastBlock = !block.next().isValid();
        if (point.y() < y + blockHeight || lastBlock)
        {
            const QTextLayout* textLayout = block.layout();
            for (int index = 0; index < textLayout->lineCount(); ++index)
            {
                const QTextLine line = textLayout->lineAt(index);
                if (point.y() < y + line.y() + line.height() || index == textLayout->lineCount() - 1)
                {
                    return block.position() + line.xToCursor(point.x() - _padding);
                }
            }
            return block.position();
        }
        y += blockHeight;
    }

    return 0;
}

/*****************************************************
函数名称：void TrafficTextView::setTop(const QTextBlock& block, int line)
入口参数：block为顶部块，line为块内起始行
出口参数：无
函数功能：记录顶部块起点与块内行号
*****************************************************/
void TrafficTextView::setTop(const QTextBlock& block, int line)
{
    if (_top.isNull() || !block.isValid())
    {
        return;
    }

    _top.setPosition(block.position());
    _topLine = qMax(0, line);
}

/*****************************************************
函数名称：void TrafficTextView::scrollLines(int lines)
入口参数：lines为滚动行数，正数向下
出口参数：无
函数功能：沿块逐行移动顶部位置，越界时停在开头或底部
*****************************************************/
void TrafficTextView::scrollLines(int lines)
{
    TrafficTextLayout* layout = textLayout();
    if (layout == nullptr || lines == 0)
    {
        return;
    }

    QTextBlock block = _top.block();
    int line = _topLine;
    if (lines > 0)
    {
        while (lines > 0)
        {
            layout->ensureBlockLayout(block);
            const int count = block.layout()->lineCount();
            const int remainingInBlock = count - 1 - line;
            if (lines <= remainingInBlock)
            {
                line += lines;
                break;
            }
            lines -= remainingInBlock + 1;
            if (!block.next().isValid())
            {
                line = qMax(0, count - 1);
                break;
            }
            block = block.next();
            line = 0;
        }
    }
    else
    {
        lines = -lines;
        while (lines > 0)
        {
            if (line >= lines)
            {
                line -= lines;
                break;
            }
            lines -= line + 1;
            if (!block.previous().isValid())
            {
                line = 0;
                break;
            }
            block = block.previous();
            layout->ensureBlockLayout(block);
            line = qMax(0, block.layout()->lineCount() - 1);
        }
    }

    setTop(block, line);
    clampTop();
    scheduleRefresh();
}

/*****************************************************
函数名称：void TrafficTextView::clampTop()
入口参数：无
出口参数：无
函数功能：顶部对齐到块起点并修正行号；顶部以下内容不足一屏时回退到底部位置
*****************************************************/
void TrafficTextView::clampTop()
{
    TrafficTextLayout* layout = textLayout();
    if (layout == nullptr)
    {
        return;
    }

    const QTextBlock block = _top.block();
    if (!block.isValid())
    {
        return;
    }

    layout->ensureBlockLayout(block);
    const int count = block.layout()->lineCount();
    _topLine = qBound(0, _topLine, qMax(0, count - 1));
    if (_top.position() != block.position())
    {
        _top.setPosition(block.position());
    }

    const qreal available = viewportHeight();
    qreal remaining = layout->blockHeight(block) - (count > 0 ? block.layout()->lineAt(_topLine).y() : 0.0);
    for (QTextBlock next = block.next(); next.isValid() && remaining < available; next = next.next())
    {
        remaining += layout->blockHeight(next);
    }
    if (remaining >= available)
    {
        return;
    }

    QTextBlock bottomBlock;
    int bottomLine = 0;
    bottomTop(&bottomBlock, &bottomLine);
    setTop(bottomBlock, bottomLine);
}

/*****************************************************
函数名称：void TrafficTextView::bottomTop(QTextBlock* block, int* line) const
入口参数：block、line为输出的顶部块与块内行号
出口参数：无
函数功能：从最后一行向上累计行高到一屏，得到滚动到底部时的顶部位置
*****************************************************/
void TrafficTextView::bottomTop(QTextBlock* block, int* line) const
{
    TrafficTextLayout* layout = textLayout();
    *block = _document != nullptr ? _document->begin() : QTextBlock();
    *line = 0;
    if (layout == nullptr)
    {
        return;
    }

    const qreal available = viewportHeight();
    qreal accumulated = 0.0;
    for (QTextBlock current = _document->lastBlock(); current.isValid(); current = current.previous())
    {
        layout->ensureBlockLayout(current);
        const QTextLayout* textLayout = current.layout();
        for (int index = textLayout->lineCount() - 1; index >= 0; --index)
        {
            accumulated += textLayout->lineAt(index).height();
            if (accumulated <= available + 0.5)
            {
                continue;
            }

            if (index + 1 < textLayout->lineCount())
            {
                *block = current;
                *line = index + 1;
            }
            else if (current.next().isValid())
            {
                *block = current.next();
                *line = 0;
            }
            else
            {
                // 单行就超过一屏高度时停在这一行。
                *block = current;
                *line = index;
            }
            return;
        }
    }
}

/*****************************************************
函数名称：void TrafficTextView::scheduleRefresh()
入口参数：无
出口参数：无
函数功能：安排帧前刷新统计并重绘
*****************************************************/
void TrafficTextView::scheduleRefresh()
{
    polish();
    update();
}

/*****************************************************
函数名称：void TrafficTextView::moveCursor(int position, bool keepAnchor)
入口参数：position为字符位置，keepAnchor为真时保留锚点扩展选择
出口参数：无
函数功能：移动选择光标并在选择变化时通知界面
*****************************************************/
void TrafficTextView::moveCursor(int position, bool keepAnchor)
{
    if (_document == nullptr || _cursor.isNull())
    {
        return;
    }

    const int start = selectionStart();
    const int end = selectionEnd();
    _cursor.setPosition(qBound(0, position, _document->characterCount() - 1),
                        keepAnchor ? QTextCursor::KeepAnchor : QTextCursor::MoveAnchor);
    if (start != selectionStart() || end != selectionEnd())
    {
        emit selectionChanged();
        update();
    }
}

/*****************************************************
函数名称：void TrafficTextView::onAutoScroll()
入口参数：无
出口参数：无
函数功能：按指针出界距离滚动 1~10 行，并把选择扩展到边缘行
*****************************************************/
void TrafficTextView::onAutoScroll()
{
    const qreal overflow = _dragPoint.y() < 0.0 ? _dragPoint.y() : _dragPoint.y() - height();
    if (overflow == 0.0)
    {
        _autoScrollTimer->stop();
        return;
    }

    const int lines = qBound(1, static_cast<int>(qAbs(overflow) / lineSpacing()) + 1, kAutoScrollMaxLines);
    scrollLines(overflow < 0.0 ? -lines : lines);
    const QPointF clamped(_dragPoint.x(), qBound(0.0, _dragPoint.y(), height()));
    moveCursor(positionAt(clamped), true);
}

/*****************************************************
函数名称：void TrafficTextView::onContentsChanged()
入口参数：无
出口参数：无
函数功能：文档内容或排版变化后安排刷新
*****************************************************/
void TrafficTextView::onContentsChanged()
{
    scheduleRefresh();
}
