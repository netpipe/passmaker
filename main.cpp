#include <QApplication>
#include <QWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QLabel>
#include <QSpinBox>
#include <QSlider>
#include <QCheckBox>
#include <QPushButton>
#include <QLineEdit>
#include <QProgressBar>
#include <QListWidget>
#include <QClipboard>
#include <QFontDatabase>
#include <random>
#include <QStringList>
#include <QAbstractItemView>
#include <cmath>

class PasswordGeneratorWidget : public QWidget
{
public:
    explicit PasswordGeneratorWidget(QWidget *parent = nullptr)
        : QWidget(parent),
          m_syncingLength(false)
    {
        buildUi();
        connectSignals();
        updateControls();
        refreshPassword(false);
    }

private:
    void buildUi()
    {
        setWindowTitle(tr("Advanced Password Generator"));
        resize(640, 660);

        QVBoxLayout *root = new QVBoxLayout(this);

        // Settings
        QGroupBox *settingsBox = new QGroupBox(tr("Generator settings"), this);
        QGridLayout *grid = new QGridLayout(settingsBox);

        QLabel *lengthLabel = new QLabel(tr("Password length:"), settingsBox);

        lengthSlider = new QSlider(Qt::Horizontal, settingsBox);
        lengthSlider->setRange(4, 256);
        lengthSlider->setValue(20);
        lengthSlider->setToolTip(tr("Drag to choose password length."));

        lengthSpin = new QSpinBox(settingsBox);
        lengthSpin->setRange(4, 256);
        lengthSpin->setValue(20);
        lengthSpin->setSuffix(tr(" characters"));
        lengthSpin->setToolTip(tr("Exact password length."));

        QHBoxLayout *lengthLayout = new QHBoxLayout;
        lengthLayout->addWidget(lengthSlider);
        lengthLayout->addWidget(lengthSpin);

        grid->addWidget(lengthLabel, 0, 0);
        grid->addLayout(lengthLayout, 0, 1);

        lowerCheck = new QCheckBox(tr("Lowercase (a-z)"), settingsBox);
        upperCheck = new QCheckBox(tr("Uppercase (A-Z)"), settingsBox);
        digitCheck = new QCheckBox(tr("Digits (0-9)"), settingsBox);
        symbolCheck = new QCheckBox(tr("Symbols (!@#$%^&*)"), settingsBox);
        excludeAmbiguousCheck = new QCheckBox(tr("Exclude look-alike characters (0O1lI|)"), settingsBox);
        requireEachCheck = new QCheckBox(tr("Require one character from each selected type"), settingsBox);

        lowerCheck->setChecked(true);
        upperCheck->setChecked(true);
        digitCheck->setChecked(true);
        symbolCheck->setChecked(true);
        excludeAmbiguousCheck->setChecked(false);
        requireEachCheck->setChecked(true);

        grid->addWidget(lowerCheck, 1, 0);
        grid->addWidget(upperCheck, 1, 1);
        grid->addWidget(digitCheck, 2, 0);
        grid->addWidget(symbolCheck, 2, 1);
        grid->addWidget(excludeAmbiguousCheck, 3, 0, 1, 2);
        grid->addWidget(requireEachCheck, 4, 0, 1, 2);
        grid->setColumnStretch(1, 1);

        // Output
        QGroupBox *outputBox = new QGroupBox(tr("Generated password"), this);
        QVBoxLayout *outputLayout = new QVBoxLayout(outputBox);

        passwordEdit = new QLineEdit(outputBox);
        passwordEdit->setReadOnly(true);
        passwordEdit->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
        passwordEdit->setMinimumHeight(38);
        passwordEdit->setToolTip(tr("Read-only generated password. Use Copy to copy it."));

        generateButton = new QPushButton(tr("Generate"), outputBox);
        copyButton = new QPushButton(tr("Copy"), outputBox);
        generateButton->setDefault(true);

        QHBoxLayout *outputButtonLayout = new QHBoxLayout;
        outputButtonLayout->addWidget(generateButton);
        outputButtonLayout->addWidget(copyButton);
        outputButtonLayout->addStretch(1);

        strengthBar = new QProgressBar(outputBox);
        strengthBar->setRange(0, 128);
        strengthBar->setValue(0);
        strengthBar->setTextVisible(true);
        strengthBar->setFormat("%v bits");

        entropyLabel = new QLabel(tr("Entropy: 0 bits"), outputBox);
        statusLabel = new QLabel(tr("Ready."), outputBox);
        statusLabel->setWordWrap(true);

        outputLayout->addWidget(passwordEdit);
        outputLayout->addLayout(outputButtonLayout);
        outputLayout->addWidget(strengthBar);
        outputLayout->addWidget(entropyLabel);
        outputLayout->addWidget(statusLabel);

        // History
        QGroupBox *historyBox = new QGroupBox(tr("History (kept only in this window)"), this);
        QVBoxLayout *historyLayout = new QVBoxLayout(historyBox);

        historyList = new QListWidget(historyBox);
        historyList->setSelectionMode(QAbstractItemView::SingleSelection);
        historyList->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));

        copySelectedButton = new QPushButton(tr("Copy Selected"), historyBox);
        clearHistoryButton = new QPushButton(tr("Clear History"), historyBox);

        QHBoxLayout *historyButtonLayout = new QHBoxLayout;
        historyButtonLayout->addWidget(copySelectedButton);
        historyButtonLayout->addWidget(clearHistoryButton);
        historyButtonLayout->addStretch(1);

        historyLayout->addWidget(historyList);
        historyLayout->addLayout(historyButtonLayout);

        root->addWidget(settingsBox);
        root->addWidget(outputBox);
        root->addWidget(historyBox);
    }

    void connectSignals()
    {
        auto settingChanged = [this]() {
            updateControls();
            refreshPassword(false);
        };

        connect(lowerCheck, &QCheckBox::toggled, this, settingChanged);
        connect(upperCheck, &QCheckBox::toggled, this, settingChanged);
        connect(digitCheck, &QCheckBox::toggled, this, settingChanged);
        connect(symbolCheck, &QCheckBox::toggled, this, settingChanged);
        connect(excludeAmbiguousCheck, &QCheckBox::toggled, this, settingChanged);
        connect(requireEachCheck, &QCheckBox::toggled, this, settingChanged);

        connect(lengthSlider, &QSlider::valueChanged, this, [this](int value) {
            setLength(value);
        });

        connect(lengthSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int value) {
            setLength(value);
        });

        connect(generateButton, &QPushButton::clicked, this, [this]() {
            refreshPassword(true);
        });

        connect(copyButton, &QPushButton::clicked, this, [this]() {
            copyText(passwordEdit->text(), tr("Current password copied to clipboard."));
        });

        connect(copySelectedButton, &QPushButton::clicked, this, [this]() {
            QListWidgetItem *item = historyList->currentItem();
            if (item)
                copyText(item->text(), tr("Selected history password copied to clipboard."));
            else
                statusLabel->setText(tr("Select a history item first."));
        });

        connect(clearHistoryButton, &QPushButton::clicked, this, [this]() {
            historyList->clear();
            statusLabel->setText(tr("History cleared."));
        });

        connect(historyList, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *item) {
            if (item)
                copyText(item->text(), tr("History password copied to clipboard."));
        });
    }

    void setLength(int value)
    {
        if (m_syncingLength)
            return;

        m_syncingLength = true;

        if (lengthSpin->value() != value)
            lengthSpin->setValue(value);

        if (lengthSlider->value() != value)
            lengthSlider->setValue(value);

        m_syncingLength = false;

        updateControls();
        refreshPassword(false);
    }

    QString cleanPool(const QString &pool) const
    {
        if (!excludeAmbiguousCheck->isChecked())
            return pool;

        const QString ambiguous = QStringLiteral("0O1lI|");
        QString result;
        result.reserve(pool.size());

        for (QChar c : pool) {
            if (!ambiguous.contains(c))
                result.append(c);
        }

        return result;
    }

    QStringList selectedPools() const
    {
        QStringList pools;

        if (lowerCheck->isChecked()) {
            QString pool = cleanPool(QStringLiteral("abcdefghijklmnopqrstuvwxyz"));
            if (!pool.isEmpty())
                pools << pool;
        }

        if (upperCheck->isChecked()) {
            QString pool = cleanPool(QStringLiteral("ABCDEFGHIJKLMNOPQRSTUVWXYZ"));
            if (!pool.isEmpty())
                pools << pool;
        }

        if (digitCheck->isChecked()) {
            QString pool = cleanPool(QStringLiteral("0123456789"));
            if (!pool.isEmpty())
                pools << pool;
        }

        if (symbolCheck->isChecked()) {
            QString pool = cleanPool(QStringLiteral("!@#$%^&*()-_=+[]{};:,.<>?/~|"));
            if (!pool.isEmpty())
                pools << pool;
        }

        return pools;
    }

    QString combinedPool() const
    {
        return selectedPools().join(QString());
    }

    int randomInt(int exclusiveMax)
    {
        if (exclusiveMax <= 0)
            return 0;

        static std::random_device rd;
        std::uniform_int_distribution<int> dist(0, exclusiveMax - 1);

        return dist(rd);
    }

    QChar randomFromPool(const QString &pool)
    {
        if (pool.isEmpty())
            return QChar();

        return pool.at(randomInt(pool.size()));
    }

    void shuffleString(QString &text)
    {
        // Fisher-Yates shuffle
        for (int i = text.size() - 1; i > 0; --i) {
            int j = randomInt(i + 1);

            QChar temp = text.at(i);
            text[i] = text.at(j);
            text[j] = temp;
        }
    }

    QString generatePassword()
    {
        QStringList pools = selectedPools();
        const int length = lengthSpin->value();

        if (pools.isEmpty() || length <= 0)
            return QString();

        QString combined = pools.join(QString());
        if (combined.isEmpty())
            return QString();

        QString password;

        // If enabled, guarantee at least one character from every selected pool.
        if (requireEachCheck->isChecked() && length >= pools.size()) {
            for (const QString &pool : pools) {
                QChar c = randomFromPool(pool);
                if (!c.isNull())
                    password.append(c);
            }
        }

        // Fill the rest from the combined pool.
        while (password.size() < length) {
            QChar c = randomFromPool(combined);
            if (c.isNull())
                break;

            password.append(c);
        }

        if (password.size() > length)
            password = password.left(length);

        // Avoid predictable positions, such as guaranteed characters always appearing first.
        shuffleString(password);

        return password;
    }

    double estimateEntropy() const
    {
        const int length = lengthSpin->value();
        const int poolSize = combinedPool().size();

        if (length <= 0 || poolSize <= 0)
            return 0.0;

        return static_cast<double>(length) *
               (std::log(static_cast<double>(poolSize)) / std::log(2.0));
    }

    QString strengthText(double entropy) const
    {
        if (entropy <= 0.0)
            return tr("invalid");
        if (entropy < 30.0)
            return tr("very weak");
        if (entropy < 50.0)
            return tr("weak");
        if (entropy < 70.0)
            return tr("good");
        if (entropy < 90.0)
            return tr("strong");

        return tr("very strong");
    }

    void updateStrength(double entropy)
    {
        const int barValue = qBound(0, static_cast<int>(entropy + 0.5), strengthBar->maximum());
        strengthBar->setValue(barValue);

        QString color;

        if (entropy < 30.0)
            color = QStringLiteral("#c0392b");
        else if (entropy < 50.0)
            color = QStringLiteral("#e67e22");
        else if (entropy < 70.0)
            color = QStringLiteral("#f39c12");
        else if (entropy < 90.0)
            color = QStringLiteral("#27ae60");
        else
            color = QStringLiteral("#1e8449");

        strengthBar->setStyleSheet(
            QStringLiteral("QProgressBar { border: 1px solid #999; border-radius: 4px; text-align: center; }"
                           "QProgressBar::chunk { background-color: %1; border-radius: 3px; }")
                .arg(color)
        );

        entropyLabel->setText(tr("Entropy: %1 bits (%2)")
                                  .arg(entropy, 0, 'f', 1)
                                  .arg(strengthText(entropy)));
    }

    void updateControls()
    {
        QStringList pools = selectedPools();
        const int length = lengthSpin->value();
        const bool requireEach = requireEachCheck->isChecked();

        bool canGenerate = true;
        QString message = tr("Ready.");

        if (pools.isEmpty()) {
            canGenerate = false;
            message = tr("Select at least one character type.");
        } else if (requireEach && length < pools.size()) {
            canGenerate = false;
            message = tr("Length must be at least %1 to require one character from each selected type.")
                          .arg(pools.size());
        }

        generateButton->setEnabled(canGenerate);
        copyButton->setEnabled(canGenerate && !passwordEdit->text().isEmpty());
        statusLabel->setText(message);
    }

    void refreshPassword(bool addToHistory)
    {
        updateControls();

        if (!generateButton->isEnabled()) {
            passwordEdit->clear();
            updateStrength(0.0);
            copyButton->setEnabled(false);
            return;
        }

        const QString password = generatePassword();

        passwordEdit->setText(password);
        updateStrength(estimateEntropy());
        copyButton->setEnabled(!password.isEmpty());

        if (addToHistory && !password.isEmpty()) {
            if (historyList->count() == 0 || historyList->item(0)->text() != password) {
                historyList->insertItem(0, password);

                while (historyList->count() > 20)
                    delete historyList->takeItem(historyList->count() - 1);
            }

            statusLabel->setText(tr("Password generated and added to history."));
        }
    }

    void copyText(const QString &text, const QString &message)
    {
        if (text.isEmpty()) {
            statusLabel->setText(tr("Nothing to copy."));
            return;
        }

        QApplication::clipboard()->setText(text);
        statusLabel->setText(message);
    }

    QSpinBox *lengthSpin;
    QSlider *lengthSlider;

    QCheckBox *lowerCheck;
    QCheckBox *upperCheck;
    QCheckBox *digitCheck;
    QCheckBox *symbolCheck;
    QCheckBox *excludeAmbiguousCheck;
    QCheckBox *requireEachCheck;

    QLineEdit *passwordEdit;

    QPushButton *generateButton;
    QPushButton *copyButton;

    QProgressBar *strengthBar;
    QLabel *entropyLabel;
    QLabel *statusLabel;

    QListWidget *historyList;
    QPushButton *copySelectedButton;
    QPushButton *clearHistoryButton;

    bool m_syncingLength;
};

int main(int argc, char *argv[])
{
    QApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QApplication::setAttribute(Qt::AA_UseHighDpiPixmaps);

    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("Advanced Password Generator"));

    PasswordGeneratorWidget window;
    window.show();

    return app.exec();
}
