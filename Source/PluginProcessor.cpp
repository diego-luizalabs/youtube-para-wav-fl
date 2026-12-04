#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <string>

namespace
{
    // O plugin roda dentro do FL Studio, que não carrega o PATH do Terminal.
    // Por isso as ferramentas são procuradas nos lugares do Homebrew.
    const char* const searchDirs[] = { "/opt/homebrew/bin", "/usr/local/bin", "/usr/bin" };
    const char* const childPath = "PATH=/opt/homebrew/bin:/usr/local/bin:/usr/bin:/bin";

    juce::File findTool (const juce::String& name)
    {
        for (auto* dir : searchDirs)
        {
            juce::File f (juce::String (dir) + "/" + name);
            if (f.existsAsFile())
                return f;
        }
        return {};
    }

    constexpr juce::uint32 timeoutMs = 10 * 60 * 1000; // 10 minutos
}

//==============================================================================
// Roda o yt-dlp sem shell (argumentos separados), lê a saída e avisa o processador.
class DownloadThread : public juce::Thread
{
public:
    DownloadThread (YouTubeParaWavProcessor& p, juce::String u)
        : juce::Thread ("YouTube para WAV"), owner (p), url (std::move (u)) {}

    ~DownloadThread() override { cancel(); }

    void cancel()
    {
        signalThreadShouldExit();
        {
            const juce::ScopedLock sl (procLock);
            process.kill();
        }
        stopThread (5000);
    }

    void run() override
    {
        const auto ytdlp  = findTool ("yt-dlp");
        const auto ffmpeg = findTool ("ffmpeg");

        if (! ytdlp.existsAsFile() || ! ffmpeg.existsAsFile())
        {
            owner.finish (false, {}, "Falta o yt-dlp ou o ffmpeg. No Terminal: brew install yt-dlp ffmpeg deno");
            return;
        }

        const auto outDir = YouTubeParaWavProcessor::getOutputFolder();
        if (! outDir.createDirectory())
        {
            owner.finish (false, {}, "Não consegui criar a pasta " + outDir.getFullPathName());
            return;
        }

        juce::StringArray args {
            "/usr/bin/env", childPath,
            ytdlp.getFullPathName(),
            "--no-playlist",
            "--extract-audio", "--audio-format", "wav",
            "--ffmpeg-location", ffmpeg.getFullPathName(),
            "--output", outDir.getFullPathName() + "/%(title).80B [%(id)s].%(ext)s",
            "--print", "after_move:filepath",
            "--no-simulate",
            "--progress", "--newline",
            "--",          // daqui em diante nada é tratado como opção
            url
        };

        owner.setStatus ("Começando...");

        {
            const juce::ScopedLock sl (procLock);
            if (threadShouldExit())
                return;
            if (! process.start (args, juce::ChildProcess::wantStdOut | juce::ChildProcess::wantStdErr))
            {
                owner.finish (false, {}, "Não consegui abrir o yt-dlp.");
                return;
            }
        }

        const auto started = juce::Time::getMillisecondCounter();
        std::string pending;
        char buf[2048];

        for (;;)
        {
            if (threadShouldExit())
            {
                process.kill();
                return;
            }

            if (juce::Time::getMillisecondCounter() - started > timeoutMs)
            {
                process.kill();
                owner.finish (false, {}, "Demorou demais (mais de 10 minutos). Tente de novo.");
                return;
            }

            const int n = process.readProcessOutput (buf, (int) sizeof (buf));

            if (n <= 0)
            {
                if (! process.isRunning())
                    break;
                juce::Thread::sleep (50);
                continue;
            }

            pending.append (buf, (size_t) n);

            for (;;)
            {
                const auto pos = pending.find_first_of ("\r\n");
                if (pos == std::string::npos)
                    break;
                handleLine (juce::String::fromUTF8 (pending.data(), (int) pos).trim());
                pending.erase (0, pos + 1);
            }
        }

        if (! pending.empty())
            handleLine (juce::String::fromUTF8 (pending.data(), (int) pending.size()).trim());

        const auto exitCode = process.getExitCode();

        if (result.existsAsFile())
            owner.finish (true, result, "Pronto! Arraste o WAV para o projeto.");
        else if (lastError.isNotEmpty())
            owner.finish (false, {}, lastError);
        else
            owner.finish (false, {}, "O yt-dlp terminou sem gerar o WAV (código " + juce::String (exitCode)
                                         + "). Rode brew upgrade yt-dlp e tente de novo.");
    }

private:
    void handleLine (const juce::String& line)
    {
        if (line.isEmpty())
            return;

        if (line.startsWith ("[download]") && line.containsChar ('%'))
        {
            auto pct = line.fromFirstOccurrenceOf ("[download]", false, false).trim()
                           .upToFirstOccurrenceOf ("%", true, false);
            owner.setStatus (pct.startsWith ("100") ? juce::String ("Convertendo para WAV...")
                                                    : "Baixando o áudio: " + pct);
        }
        else if (line.startsWith ("[ExtractAudio]"))
        {
            owner.setStatus ("Convertendo para WAV...");
        }
        else if (line.startsWith ("ERROR"))
        {
            lastError = line.fromFirstOccurrenceOf ("ERROR:", false, false).trim();
            if (lastError.isEmpty())
                lastError = line;
        }
        else if (juce::File::isAbsolutePath (line))
        {
            juce::File f (line);
            if (f.existsAsFile() && f.hasFileExtension ("wav"))
                result = f;
        }
    }

    YouTubeParaWavProcessor& owner;
    const juce::String url;
    juce::CriticalSection procLock;
    juce::ChildProcess process;
    juce::File result;
    juce::String lastError;
};

//==============================================================================
YouTubeParaWavProcessor::YouTubeParaWavProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
}

YouTubeParaWavProcessor::~YouTubeParaWavProcessor()
{
    if (thread != nullptr)
        thread->cancel();
}

bool YouTubeParaWavProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return out == layouts.getMainInputChannelSet();
}

void YouTubeParaWavProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    for (auto ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());
    // O áudio passa sem alteração.
}

juce::AudioProcessorEditor* YouTubeParaWavProcessor::createEditor()
{
    return new YouTubeParaWavEditor (*this);
}

//==============================================================================
juce::File YouTubeParaWavProcessor::getOutputFolder()
{
    return juce::File::getSpecialLocation (juce::File::userMusicDirectory)
               .getChildFile ("YouTube para FL");
}

bool YouTubeParaWavProcessor::isYouTubeUrl (const juce::String& text)
{
    const auto t = text.trim();
    if (t.length() > 500 || t.containsAnyOf (" \t\r\n\"'`"))
        return false;
    if (! (t.startsWithIgnoreCase ("https://") || t.startsWithIgnoreCase ("http://")))
        return false;

    const auto host = juce::URL (t).getDomain().toLowerCase();
    return host == "youtube.com" || host.endsWith (".youtube.com")
        || host == "youtu.be"    || host == "music.youtube.com";
}

YouTubeParaWavProcessor::Snapshot YouTubeParaWavProcessor::getSnapshot() const
{
    const juce::ScopedLock sl (lock);
    return { busy, status, lastFile, lastUrl };
}

juce::String YouTubeParaWavProcessor::startDownload (const juce::String& text)
{
    const auto url = text.trim();
    if (! isYouTubeUrl (url))
        return "Esse link não parece do YouTube (youtube.com ou youtu.be).";

    {
        const juce::ScopedLock sl (lock);
        if (busy)
            return "Já tem uma conversão em andamento.";
        busy = true;
        lastUrl = url;
        status = "Começando...";
    }

    thread.reset();   // a anterior já terminou
    thread = std::make_unique<DownloadThread> (*this, url);
    thread->startThread();
    return {};
}

void YouTubeParaWavProcessor::setStatus (const juce::String& text)
{
    const juce::ScopedLock sl (lock);
    status = text;
}

void YouTubeParaWavProcessor::finish (bool ok, const juce::File& file, const juce::String& message)
{
    const juce::ScopedLock sl (lock);
    busy = false;
    status = ok ? message : "Erro: " + message;
    if (ok)
        lastFile = file;
}

//==============================================================================
void YouTubeParaWavProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    const auto s = getSnapshot();
    juce::XmlElement xml ("YouTubeParaWav");
    xml.setAttribute ("url", s.lastUrl);
    xml.setAttribute ("file", s.lastFile.getFullPathName());
    copyXmlToBinary (xml, destData);
}

void YouTubeParaWavProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        if (! xml->hasTagName ("YouTubeParaWav"))
            return;

        const juce::ScopedLock sl (lock);
        lastUrl = xml->getStringAttribute ("url");
        const auto path = xml->getStringAttribute ("file");
        if (juce::File::isAbsolutePath (path) && juce::File (path).existsAsFile())
            lastFile = juce::File (path);
    }
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new YouTubeParaWavProcessor();
}
