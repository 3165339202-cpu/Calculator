//#include "widget.h"

#include <QApplication>
#include <QDebug>
#include <QStack>
#include <QCoreApplication>
#include <QTimer>
#include <QWidget>

#include "ui_widget.h"

class ExpressionParser
{
public:
    bool evaluate(const QString& text, double& result, QString& error)
    {
        m_text = text;
        m_pos = 0;
        m_error.clear();

        bool ok = true;
        result = parseExpression(ok);

        skipSpaces();

        if (ok && m_pos != m_text.length()) {
            setError(QStringLiteral("表达式格式错误"));
            ok = false;
        }

        error = m_error;
        return ok;
    }

private:
    QString m_text;
    int m_pos = 0;
    QString m_error;

    void skipSpaces()
    {
        while (m_pos < m_text.length() &&
               m_text.at(m_pos).isSpace()) {
            ++m_pos;
        }
    }

    void setError(const QString& text)
    {
        if (m_error.isEmpty()) {
            m_error = text;
        }
    }

    bool match(QChar ch)
    {
        skipSpaces();

        if (m_pos < m_text.length() &&
            m_text.at(m_pos) == ch) {
            ++m_pos;
            return true;
        }

        return false;
    }

    double parseExpression(bool& ok)
    {
        double value = parseTerm(ok);

        while (ok) {
            if (match(QLatin1Char('+'))) {
                value += parseTerm(ok);
            } else if (match(QLatin1Char('-'))) {
                value -= parseTerm(ok);
            } else {
                break;
            }
        }

        return value;
    }

    double parseTerm(bool& ok)
    {
        double value = parseFactor(ok);

        while (ok) {
            if (match(QLatin1Char('*'))) {
                value *= parseFactor(ok);
            } else if (match(QLatin1Char('/'))) {
                const double divisor = parseFactor(ok);

                if (!ok) {
                    return 0.0;
                }

                if (divisor == 0.0) {
                    setError(QStringLiteral("除数不能为 0"));
                    ok = false;
                    return 0.0;
                }

                value /= divisor;
            } else {
                break;
            }
        }

        return value;
    }

    double parseFactor(bool& ok)
    {
        skipSpaces();

        if (m_pos >= m_text.length()) {
            setError(QStringLiteral("表达式不完整"));
            ok = false;
            return 0.0;
        }

        // 支持正负数，例如：-2、3*-2、(-5)
        if (match(QLatin1Char('+'))) {
            return parseFactor(ok);
        }

        if (match(QLatin1Char('-'))) {
            return -parseFactor(ok);
        }

        // 处理括号
        if (match(QLatin1Char('('))) {
            const double value = parseExpression(ok);

            if (!ok) {
                return 0.0;
            }

            if (!match(QLatin1Char(')'))) {
                setError(QStringLiteral("缺少右括号"));
                ok = false;
                return 0.0;
            }

            return value;
        }

        return parseNumber(ok);
    }

    double parseNumber(bool& ok)
    {
        skipSpaces();

        const int start = m_pos;
        bool hasDigit = false;
        bool hasDot = false;

        while (m_pos < m_text.length()) {
            const QChar ch = m_text.at(m_pos);

            if (ch.isDigit()) {
                hasDigit = true;
                ++m_pos;
            } else if (ch == QLatin1Char('.') && !hasDot) {
                hasDot = true;
                ++m_pos;
            } else {
                break;
            }
        }

        if (!hasDigit) {
            setError(QStringLiteral("缺少数字"));
            ok = false;
            return 0.0;
        }

        bool numberOk = false;
        const double value =
            m_text.mid(start, m_pos - start).toDouble(&numberOk);

        if (!numberOk) {
            setError(QStringLiteral("数字格式错误"));
            ok = false;
            return 0.0;
        }

        return value;
    }
};

class CalculatorDesigner : public QWidget {
    Q_OBJECT
public:
    explicit CalculatorDesigner(QWidget* parent = nullptr)
        : QWidget(parent), ui(new Ui::CalculatorForm) {
        ui->setupUi(this);   // 表单里的控件树 + QGridLayout 全部由 Designer XML 建好

        connect(ui->btn0, &QPushButton::clicked, this, [this] { onDigit(0); });
        connect(ui->btn1, &QPushButton::clicked, this, [this] { onDigit(1); });
        connect(ui->btn2, &QPushButton::clicked, this, [this] { onDigit(2); });
        connect(ui->btn3, &QPushButton::clicked, this, [this] { onDigit(3); });
        connect(ui->btn4, &QPushButton::clicked, this, [this] { onDigit(4); });
        connect(ui->btn5, &QPushButton::clicked, this, [this] { onDigit(5); });
        connect(ui->btn6, &QPushButton::clicked, this, [this] { onDigit(6); });
        connect(ui->btn7, &QPushButton::clicked, this, [this] { onDigit(7); });
        connect(ui->btn8, &QPushButton::clicked, this, [this] { onDigit(8); });
        connect(ui->btn9, &QPushButton::clicked, this, [this] { onDigit(9); });
        connect(ui->btnDot, &QPushButton::clicked, this, [this] { onDot(); });

        connect(ui->btnPlus, &QPushButton::clicked, this, [this] { onOperator(QLatin1Char('+')); });
        connect(ui->btnMinus, &QPushButton::clicked, this, [this] { onOperator(QLatin1Char('-')); });
        connect(ui->btnMul, &QPushButton::clicked, this, [this] { onOperator(QLatin1Char('*')); });
        connect(ui->btnDiv, &QPushButton::clicked, this, [this] { onOperator(QLatin1Char('/')); });

        connect(ui->btnLef, &QPushButton::clicked, this, &CalculatorDesigner::onLeftParen);
        connect(ui->btnRig, &QPushButton::clicked, this, &CalculatorDesigner::onRightParen);
        connect(ui->btnEquals, &QPushButton::clicked, this, &CalculatorDesigner::onEquals);
        connect(ui->btnClear, &QPushButton::clicked, this, &CalculatorDesigner::onClear);
        connect(ui->btnBackspace, &QPushButton::clicked, this, &CalculatorDesigner::onBackspace);
        ui->expressionDisplay->clear();
    }

    ~CalculatorDesigner() override { delete ui; }

    // 供自测直接调用，效果等价于点击对应按钮；逻辑与 ../calculator/ 版一字不差。
    void onDigit(int digit) {
        if (m_error||m_justEvaluated) {
            onClear();
        }

        if (!ui->expressionDisplay->text().isEmpty() &&
            ui->expressionDisplay->text().endsWith(QLatin1Char(')'))) {
            return;
        }

        const QString digitText = QString::number(digit);

        const QString expression = ui->expressionDisplay->text();

        const bool isContinuingNumber =
            !expression.isEmpty() &&
            (expression.endsWith(QLatin1Char('.')) ||
             expression.back().isDigit());

        if (isContinuingNumber) {
            if (!canAppendCurrentNumber()) {
                return;
            }
        } else {
            if (!canAppendExpression()) {
                return;
            }
        }
        if (m_startNew || ui->display->text() == QStringLiteral("0")) {
            ui->display->setText(digitText);
            m_startNew = false;
        } else {
            ui->display->setText(ui->display->text() + digitText);
        }

        ui->expressionDisplay->setText(
            ui->expressionDisplay->text() + digitText
        );
    }

    void onDot() {
        if (m_error || m_justEvaluated) {
            onClear();
        }

        const QString expression = ui->expressionDisplay->text();

        const bool startNewNumber =
            expression.isEmpty() ||
            m_startNew ||
            expression.endsWith(QLatin1Char('+')) ||
            expression.endsWith(QLatin1Char('-')) ||
            expression.endsWith(QLatin1Char('*')) ||
            expression.endsWith(QLatin1Char('/')) ||
            expression.endsWith(QLatin1Char('('));

        if (startNewNumber) {
            if (!canAppendExpression(2)) {
                return;
            }

            ui->display->setText(QStringLiteral("0."));
            ui->expressionDisplay->setText(
                expression + QStringLiteral("0.")
            );

            m_startNew = false;
            return;
        }

        if (!ui->display->text().contains(QLatin1Char('.'))) {
            if (!canAppendCurrentNumber()) {
                return;
            }

            ui->display->setText(
                ui->display->text() + QStringLiteral(".")
            );

            ui->expressionDisplay->setText(
                expression + QStringLiteral(".")
            );
        }
    }

    void onOperator(QChar op) {
        if (m_error) {
            return;
        }

        if (m_justEvaluated) {
            ui->expressionDisplay->setText(ui->display->text());
            m_justEvaluated = false;
        }

        QString expression = ui->expressionDisplay->text();

        if (expression.isEmpty()) {
            if (op == QLatin1Char('-')) {
                ui->expressionDisplay->setText(QStringLiteral("-"));
                ui->display->setText(QStringLiteral("0"));
                m_startNew = true;
            }
            return;
        }

        const QChar last = expression.at(expression.length() - 1);

        const bool lastIsOperator =
            last == QLatin1Char('+') ||
            last == QLatin1Char('-') ||
            last == QLatin1Char('*') ||
            last == QLatin1Char('/');

        if (last.isDigit() ||
            last == QLatin1Char(')') ||
            last == QLatin1Char('.')) {

            if (!canAppendExpression()) {
                return;
            }

            expression += op;
            ui->expressionDisplay->setText(expression);

            m_startNew = true;
            return;
        }
        if (lastIsOperator) {
            expression[expression.length() - 1] = op;
            ui->expressionDisplay->setText(expression);
        }
    }

    void onLeftParen() {
        if (m_error||m_justEvaluated) {
            onClear();
        }

        QString expression = ui->expressionDisplay->text();

        if (expression.isEmpty()) {
            ui->expressionDisplay->setText(QStringLiteral("("));
            ui->display->setText(QStringLiteral("0"));
            m_startNew = true;
            return;
        }

        const QChar last = expression.at(expression.length() - 1);

        const bool canAddLeftParen =
            last == QLatin1Char('+') ||
            last == QLatin1Char('-') ||
            last == QLatin1Char('*') ||
            last == QLatin1Char('/') ||
            last == QLatin1Char('(');

        if (canAddLeftParen) {
            if (!canAppendExpression()) {
                return;
            }

            expression += QLatin1Char('(');
            ui->expressionDisplay->setText(expression);
            ui->display->setText(QStringLiteral("0"));
            m_startNew = true;
        }
    }

    void onRightParen() {
        if (m_error) {
            return;
        }

        QString expression = ui->expressionDisplay->text();

        if (expression.isEmpty()) {
            return;
        }

        const QChar last = expression.at(expression.length() - 1);

        if (!last.isDigit() && last != QLatin1Char(')')) {
            return;
        }

        int leftCount = 0;
        int rightCount = 0;

        for (int i = 0; i < expression.length(); ++i) {
            if (expression.at(i) == QLatin1Char('(')) {
                ++leftCount;
            } else if (expression.at(i) == QLatin1Char(')')) {
                ++rightCount;
            }
        }

        if (leftCount > rightCount) {
            if (!canAppendExpression()) {
                return;
            }

            expression += QLatin1Char(')');
            ui->expressionDisplay->setText(expression);

            m_startNew = true;
        }
    }

    void onEquals() {
        if (m_error) {
            return;
        }

        const QString expression = ui->expressionDisplay->text();

        if (expression.isEmpty()) {
            return;
        }

        ExpressionParser parser;
        double result = 0.0;
        QString errorText;

        if (!parser.evaluate(expression, result, errorText)) {
            ui->display->setText(QStringLiteral("Error"));
            ui->expressionDisplay->setText(
                expression + QStringLiteral("  【") + errorText + QStringLiteral("】")
            );

            m_error = true;
            m_startNew = true;
            return;
        }

        ui->display->setText(QString::number(result, 'g', 15));
        ui->expressionDisplay->setText(expression + QStringLiteral(" ="));

        m_startNew = true;
        m_justEvaluated = true;
    }

    void onClear() {
        ui->display->setText(QStringLiteral("0"));
        ui->expressionDisplay->clear();
        m_pendingValue = 0.0;
        m_pendingOp = QChar();
        m_startNew = false;
        m_error = false;
        m_justEvaluated = false;
    }

    void onBackspace() {
        // Error 或刚按过等号时，退格直接回到初始状态
        if (m_error || m_justEvaluated) {
            onClear();
            return;
        }

        QString expression = ui->expressionDisplay->text();

        if (expression.isEmpty()) {
            return;
        }

        expression.chop(1);
        ui->expressionDisplay->setText(expression);

        if (expression.isEmpty()) {
            ui->display->setText(QStringLiteral("0"));
            m_startNew = false;
            return;
        }

        const QChar last = expression.at(expression.length() - 1);

        if (last.isDigit() || last == QLatin1Char('.')) {
            ui->display->setText(currentInputText(expression));
            m_startNew = false;
        } else {
            ui->display->setText(QStringLiteral("0"));
            m_startNew = true;
        }
    }

    QString displayText() const { return ui->display->text(); }

private:
    static const int MAX_EXPRESSION_LENGTH = 200;
    static const int MAX_OPERAND_LENGTH = 30;

    bool canAppendExpression(int addCount = 1) const {
        return ui->expressionDisplay->text().length() + addCount
               <= MAX_EXPRESSION_LENGTH;
    }

    bool canAppendCurrentNumber(int addCount = 1) const {
        const QString expression = ui->expressionDisplay->text();

        if (expression.length() + addCount > MAX_EXPRESSION_LENGTH) {
            return false;
        }

        QString currentNumber = currentInputText(expression);
        currentNumber.remove(QLatin1Char('-'));

        return currentNumber.length() + addCount
               <= MAX_OPERAND_LENGTH;
    }
    QString currentInputText(const QString& expression) const {
        if (expression.isEmpty()) {
            return QStringLiteral("0");
        }

        int end = expression.length() - 1;

        if (!expression.at(end).isDigit() &&
            expression.at(end) != QLatin1Char('.')) {
            return QStringLiteral("0");
        }

        int begin = end;

        while (begin >= 0 &&
               (expression.at(begin).isDigit() ||
                expression.at(begin) == QLatin1Char('.'))) {
            --begin;
        }

        if (begin >= 0 && expression.at(begin) == QLatin1Char('-')) {
            const bool isNegative =
                begin == 0 ||
                expression.at(begin - 1) == QLatin1Char('(') ||
                expression.at(begin - 1) == QLatin1Char('+') ||
                expression.at(begin - 1) == QLatin1Char('-') ||
                expression.at(begin - 1) == QLatin1Char('*') ||
                expression.at(begin - 1) == QLatin1Char('/');

            if (isNegative) {
                --begin;
            }
        }

        return expression.mid(begin + 1, end - begin);
    }
    void compute() {
        if (m_pendingOp.isNull()) return;
        const double rhs = ui->display->text().toDouble();
        double result = 0.0;
        if (m_pendingOp == QLatin1Char('+')) result = m_pendingValue + rhs;
        else if (m_pendingOp == QLatin1Char('-')) result = m_pendingValue - rhs;
        else if (m_pendingOp == QLatin1Char('*')) result = m_pendingValue * rhs;
        else if (m_pendingOp == QLatin1Char('/')) {
            if (rhs == 0.0) { showError(); return; }
            result = m_pendingValue / rhs;
        }
        ui->display->setText(QString::number(result, 'g', 12));
        m_pendingValue = result;
        m_startNew = true;
    }

    void showError() {
        ui->display->setText(QStringLiteral("Error"));
        m_error = true;
        m_startNew = true;
    }

    Ui::CalculatorForm* ui;
    double m_pendingValue = 0.0;
    QChar m_pendingOp;
    bool m_startNew = false;
    bool m_error = false;
    bool m_justEvaluated = false;
};

// ------------------------------------------------------------ 自测入口 ----
// 与 ../calculator/qt_calculator.cpp 完全相同的 5 组用例：验证「界面搭建方式
// 换了，行为不变」。

static bool expectEqual(const char* label, const QString& actual, const QString& expected) {
    if (actual != expected) {
        qCritical() << "自测失败：" << label << "实际=" << actual << "预期=" << expected;
        return false;
    }
    qInfo() << "自测通过：" << label << "=>" << actual;
    return true;
}

static bool runSelfTest(CalculatorDesigner* calc) {
    calc->onClear();
    calc->onDigit(7); calc->onOperator(QLatin1Char('+')); calc->onDigit(3); calc->onEquals();
    if (!expectEqual("7 + 3 =", calc->displayText(), QStringLiteral("10"))) return false;

    calc->onClear();
    calc->onDigit(6); calc->onOperator(QLatin1Char('/')); calc->onDigit(0); calc->onEquals();
    if (!expectEqual("6 ÷ 0 =", calc->displayText(), QStringLiteral("Error"))) return false;

    calc->onClear();
    calc->onDigit(4); calc->onDot(); calc->onDigit(5);
    calc->onOperator(QLatin1Char('+'));
    calc->onDigit(0); calc->onDot(); calc->onDigit(5);
    calc->onEquals();
    if (!expectEqual("4.5 + 0.5 =", calc->displayText(), QStringLiteral("5"))) return false;

    calc->onClear();
    calc->onDigit(1); calc->onDigit(2); calc->onBackspace();
    if (!expectEqual("12 退格", calc->displayText(), QStringLiteral("1"))) return false;

    calc->onClear();
    calc->onDigit(2); calc->onOperator(QLatin1Char('+'));
    calc->onDigit(3); calc->onOperator(QLatin1Char('+'));
    calc->onDigit(4); calc->onEquals();
    if (!expectEqual("2 + 3 + 4 =（链式运算）", calc->displayText(), QStringLiteral("9"))) return false;

    return true;
}

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    CalculatorDesigner calc;
    calc.show();

    if (qgetenv("QT_QPA_PLATFORM") == "offscreen") {
        QTimer::singleShot(0, &calc, [&calc] {
            const bool ok = runSelfTest(&calc);
            QCoreApplication::exit(ok ? 0 : 1);
        });
    }
    return app.exec();
}

#include "main.moc"
