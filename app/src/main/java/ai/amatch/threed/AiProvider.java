package ai.amatch.threed;

public enum AiProvider {
    GEMINI("Google Gemini", "gemini-4.0-flash", "https://generativelanguage.googleapis.com"),
    OPENAI("OpenAI GPT", "gpt-4o-mini", "https://api.openai.com/v1"),
    ANTHROPIC("Anthropic Claude", "claude-sonnet-4-5", "https://api.anthropic.com"),
    NVIDIA_NIM("NVIDIA NIM", "meta/llama-3.1-70b-instruct", "https://integrate.api.nvidia.com/v1"),
    GROK("xAI Grok", "grok-4", "https://api.x.ai/v1"),
    TRIPO("Tripo 3D", "v3.1-20260211", "https://openapi.tripo3d.ai/v3");

    public final String label;
    public final String defaultModel;
    public final String baseUrl;
    AiProvider(String label, String defaultModel, String baseUrl) { this.label = label; this.defaultModel = defaultModel; this.baseUrl = baseUrl; }
    @Override public String toString() { return label; }
}
