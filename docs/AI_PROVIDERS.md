# Providers de IA do AMATCH 3D AI

A aplicação não executa uma IA local. O chat fica bloqueado até o utilizador escolher um provider e introduzir uma API key. As chaves são guardadas localmente apenas para a sessão da aplicação; para produção, deve existir um proxy/backend autenticado, porque as documentações dos fornecedores recomendam não distribuir chaves permanentes num APK.

## Providers suportados

- **Google Gemini:** `POST /v1beta/models/{model}:generateContent`, header `x-goog-api-key`, resposta multimodal com `candidates`; JSON estruturado através de `responseMimeType` e `responseSchema`. [Documentação oficial](https://ai.google.dev/gemini-api/docs/api-key)
- **OpenAI GPT:** `POST /v1/responses` é a API recomendada; a implementação Android usa o formato compatível de chat enquanto o adaptador Responses é consolidado. JSON estruturado deve ser validado antes de alterar a cena. [Documentação oficial](https://platform.openai.com/api/reference/resources/responses/methods/create)
- **Anthropic Claude:** `POST /v1/messages`, headers `x-api-key` e `anthropic-version`, resposta em blocos de conteúdo; structured outputs são validados no adaptador. [Documentação oficial](https://docs.anthropic.com/en/api/messages/create)
- **NVIDIA NIM:** `/v1/chat/completions` em `integrate.api.nvidia.com`; a família NIM pode usar `guided_json`. O endpoint TRELLIS é separado e devolve artefactos 3D em base64. [Documentação oficial](https://build.nvidia.com/llms.txt)
- **xAI Grok:** `https://api.x.ai/v1`; Responses API é preferida, com Chat Completions compatível como fallback. Structured outputs são usados para comandos da cena. [Documentação oficial](https://docs.x.ai/developers/model-capabilities/text/generate-text)
- **Tripo AI:** `POST /v3/generation/text-to-model`, seguido de consulta assíncrona de task e download do GLB. Não é um chat: é o provider de geração de asset 3D. [Documentação oficial](https://developers.tripo3d.ai/en/docs/introduction)

## Contrato interno

Todos os providers de chat devem devolver e validar:

```json
{
  "command": "add_cube | move | extrude | sculpt_grab | ...",
  "parameters": {},
  "message": "Explicação curta para o chat"
}
```

A UI nunca altera a cena diretamente com texto livre. Primeiro valida `command` e `parameters`, depois cria uma operação no histórico undo/redo. Respostas inválidas, recusas, timeouts, quotas e erros de autenticação deixam a cena intacta.

## Segurança

A integração direta com uma API key no cliente é adequada apenas para protótipo pessoal. Para distribuição pública, o Android deve chamar um backend AMATCH autenticado, e esse backend deve armazenar as chaves em secrets, aplicar quotas e encaminhar apenas pedidos autorizados.
