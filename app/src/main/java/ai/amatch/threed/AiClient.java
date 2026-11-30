package ai.amatch.threed;

import org.json.JSONArray;
import org.json.JSONObject;
import java.io.*;
import java.net.*;
import java.nio.charset.StandardCharsets;

public final class AiClient {
    public interface Callback { void onSuccess(String text); void onError(String message); }
    private AiClient() {}
    public static void send(AiProvider provider, String key, String model, String prompt, Callback callback) {
        new Thread(() -> { try { String result = provider == AiProvider.TRIPO ? tripo(provider, key, model, prompt) : chat(provider, key, model, prompt); callback.onSuccess(result); } catch (Exception e) { callback.onError(e.getMessage() == null ? "Falha de rede" : e.getMessage()); } }).start();
    }
    private static String chat(AiProvider p, String key, String model, String prompt) throws Exception {
        HttpURLConnection c = open(p.baseUrl + (p == AiProvider.GEMINI ? "/v1beta/models/" + model + ":generateContent" : p == AiProvider.ANTHROPIC ? "/v1/messages" : "/chat/completions"));
        c.setRequestProperty("Content-Type", "application/json");
        if (p == AiProvider.GEMINI) c.setRequestProperty("x-goog-api-key", key); else if (p == AiProvider.ANTHROPIC) { c.setRequestProperty("x-api-key", key); c.setRequestProperty("anthropic-version", "2023-06-01"); } else c.setRequestProperty("Authorization", "Bearer " + key);
        JSONObject body;
        if (p == AiProvider.GEMINI) body = new JSONObject().put("contents", new JSONArray().put(new JSONObject().put("role", "user").put("parts", new JSONArray().put(new JSONObject().put("text", system() + "\n" + prompt))))).put("generationConfig", new JSONObject().put("responseMimeType", "application/json"));
        else if (p == AiProvider.ANTHROPIC) body = new JSONObject().put("model", model).put("max_tokens", 1200).put("system", system()).put("messages", new JSONArray().put(new JSONObject().put("role", "user").put("content", prompt)));
        else body = new JSONObject().put("model", model).put("temperature", .15).put("messages", new JSONArray().put(new JSONObject().put("role", "system").put("content", system())).put(new JSONObject().put("role", "user").put("content", prompt))).put("response_format", new JSONObject().put("type", "json_object"));
        int code = post(c, body.toString()); String response = read(code >= 200 && code < 300 ? c.getInputStream() : c.getErrorStream()); if (code < 200 || code >= 300) throw new IOException("HTTP " + code + ": " + response); return extract(p, response);
    }
    private static String tripo(AiProvider p, String key, String model, String prompt) throws Exception { HttpURLConnection c=open(p.baseUrl+"/generation/text-to-model");c.setRequestProperty("Authorization","Bearer "+key);c.setRequestProperty("Content-Type","application/json");int code=post(c,new JSONObject().put("model",model).put("prompt",prompt).put("face_limit",100000).put("texture",true).put("pbr",true).toString());String r=read(code>=200&&code<300?c.getInputStream():c.getErrorStream());if(code<200||code>=300)throw new IOException("HTTP "+code+": "+r);JSONObject data=new JSONObject(r).optJSONObject("data");return "Tripo task criada: " + (data == null ? r : data.optString("task_id")); }
    private static String system(){return "És um assistente de modelação do AMATCH 3D AI. Responde APENAS JSON com {command:string, parameters:object, message:string}. command deve ser uma destas: add_cube, add_sphere, add_cylinder, add_cone, duplicate, delete, move, rotate, scale, extrude, inset, bevel, subdivide, dissolve, mirror, bridge, knife, sculpt_grab, sculpt_inflate, sculpt_smooth, set_wireframe. Nunca inventes APIs ou comandos.";}
    private static String extract(AiProvider p,String r)throws Exception{JSONObject j=new JSONObject(r);if(p==AiProvider.GEMINI)return j.getJSONArray("candidates").getJSONObject(0).getJSONObject("content").getJSONArray("parts").getJSONObject(0).getString("text");if(p==AiProvider.ANTHROPIC)return j.getJSONArray("content").getJSONObject(0).getString("text");return j.optString("output_text",j.getJSONArray("choices").getJSONObject(0).getJSONObject("message").getString("content"));}
    private static HttpURLConnection open(String url)throws Exception{HttpURLConnection c=(HttpURLConnection)new URL(url).openConnection();c.setRequestMethod("POST");c.setConnectTimeout(20000);c.setReadTimeout(60000);c.setDoOutput(true);return c;}
    private static int post(HttpURLConnection c,String payload)throws Exception{try(OutputStream out=c.getOutputStream()){out.write(payload.getBytes(StandardCharsets.UTF_8));}return c.getResponseCode();}
    private static String read(InputStream in)throws Exception{if(in==null)return "";StringBuilder s=new StringBuilder();try(BufferedReader b=new BufferedReader(new InputStreamReader(in,StandardCharsets.UTF_8))){String line;while((line=b.readLine())!=null)s.append(line);}return s.toString();}
}
