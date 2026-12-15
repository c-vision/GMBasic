// FILE: AI.Tests.ChatTranscriptsJinjaTests
// ChatTranscripts usa il motore Jinja C (LLMJinja in libgmb_bsp) tramite JinjaNative:
// verifica il render con messaggi/token, la validazione eager e il fallback su template invalido.
using System.Text.Json;
using Basic.Providers;
using FluentAssertions;

namespace AI.Tests;

[Trait(AITestCategories.Name, AITestCategories.Fast)]
public sealed class ChatTranscriptsJinjaTests
{
    [Fact(DisplayName = "ChatTranscripts.FromGgufMeta rende il template col motore Jinja C")]
    public void FromGgufMeta_Renders_Template_With_Messages_And_Tokens()
    {
        const string tpl = "{{ bos_token }}{% for m in messages %}[{{ m.role }}={{ m.content }}]{% endfor %}{% if add_generation_prompt %}<assistant>{% endif %}{{ eos_token }}";
        var t = ChatTranscripts.FromGgufMeta("generic", tpl, "<eos>", "<bos>");
        t.Should().NotBeNull();
        t!.Value.DefaultEosToken.Should().Be("<eos>");

        var s = t.Value.Build([("user", "Ciao"), ("assistant", "Ok")], addAssistantOpener: true);
        s.Should().Be("<bos>[user=Ciao][assistant=Ok]<assistant><eos>");
    }

    [Fact(DisplayName = "ChatTranscripts: template Jinja non valido → null (fallback)")]
    public void FromGgufMeta_Invalid_Template_Returns_Null()
    {
        ChatTranscripts.FromGgufMeta("generic", "{% if %}rotto", "<eos>", "<bos>").Should().BeNull();
    }

    [Fact(DisplayName = "ChatTranscripts.ResolveFromDir carica chat_template e token dal config")]
    public void ResolveFromDir_Reads_Template_And_Tokens()
    {
        var dir = Path.Combine(Path.GetTempPath(), "gmb_chat_tpl_" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(dir);
        try
        {
            var cfg = new Dictionary<string, object?>
            {
                ["chat_template"] = "{{ bos_token }}{{ messages[0].role }}:{{ messages[0].content }}{{ eos_token }}",
                ["bos_token"] = "<s>",
                ["eos_token"] = "</s>",
            };
            File.WriteAllText(Path.Combine(dir, "tokenizer_config.json"), JsonSerializer.Serialize(cfg));

            var t = ChatTranscripts.ResolveFromDir(dir);
            t.Should().NotBeNull();
            t!.Value.DefaultEosToken.Should().Be("</s>");
            t.Value.Build([("user", "ciao")], addAssistantOpener: false).Should().Be("<s>user:ciao</s>");
        }
        finally
        {
            try { Directory.Delete(dir, true); } catch { }
        }
    }
}
