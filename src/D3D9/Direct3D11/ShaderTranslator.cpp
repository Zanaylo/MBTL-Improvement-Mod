#include "D3D9/Direct3D11/ShaderTranslator.h"

#include "Core/utils.h"

#include <cstring>
#include <map>

namespace {

using Device11::InterpolatorSlot;
using Device11::ShaderInput;
using Device11::TranslatedShader;

constexpr DWORD kEnd = 0x0000FFFF;
constexpr DWORD kComment = 0x0000FFFE;
constexpr DWORD kParameterBit = 0x80000000;
constexpr DWORD kPredicated = 0x10000000;
constexpr UINT kVertexKind = 0xFFFE;
constexpr UINT kPixelKind = 0xFFFF;
constexpr UINT kTexcoords = 10;
constexpr UINT kFirstTexcoord = 2;
constexpr UINT kColours = 2;
constexpr int kFullMask = 15;
constexpr DWORD kProject = 1;
constexpr DWORD kBias = 2;

const char* const kComponents = "xyzw";

struct Parameter
{
	UINT type = 0;
	UINT number = 0;
	int mask = kFullMask;
	UINT swizzle = 0xE4;
	UINT modifier = 0;
	int shift = 0;
	bool relative = false;
	std::string index;
};

struct Declared
{
	UINT number;
	int mask;
	UINT usage;
	UINT usageIndex;
};

class Translator
{
public:
	Translator(const DWORD* tokens, size_t count) : m_tokens(tokens), m_count(count) {}

	TranslatedShader Run()
	{
		if (m_count < 2)
			return Failed("it is empty");

		const UINT kind = m_tokens[0] >> 16;
		m_isPixel = kind == kPixelKind;
		m_major = static_cast<int>(m_tokens[0] >> 8 & 0xFF);

		if ((kind != kPixelKind && kind != kVertexKind) || (m_isPixel && m_major < 2))
			return Failed(Formatted("version %08lx", m_tokens[0]));

		m_at = 1;

		while (m_at < m_count && m_tokens[m_at] != kEnd && m_out.error.empty())
			Instruction();

		if (!m_out.error.empty())
			return std::move(m_out);

		m_out.source = m_isPixel ? PixelSource() : VertexSource();
		return std::move(m_out);
	}

private:
	TranslatedShader Failed(const std::string& why)
	{
		Refuse(why);
		return std::move(m_out);
	}

	void Refuse(const std::string& why)
	{
		if (m_out.error.empty())
			m_out.error = why;
	}

	void Line(const std::string& text)
	{
		m_body += std::string(static_cast<size_t>(m_depth) + 1, '\t') + text + "\n";
	}

	UINT RegisterType(DWORD token) const
	{
		return (token >> 28 & 7) | (token >> 8 & 0x18);
	}

	std::string RelativeIndex()
	{
		if (m_major < 2)
			return "a0.x";

		const DWORD token = m_tokens[m_at++];
		const char component = kComponents[token >> 16 & 3];
		return RegisterType(token) == D3DSPR_LOOP ? std::string("aL") : std::string("a0.") + component;
	}

	Parameter Read(bool destination)
	{
		const DWORD token = m_tokens[m_at++];
		Parameter parameter;
		parameter.type = RegisterType(token);
		parameter.number = token & 0x7FF;
		parameter.relative = (token & 1u << 13) != 0;

		if (destination)
		{
			parameter.mask = static_cast<int>(token >> 16 & 15);
			parameter.modifier = token >> 20 & 15;
			const int shift = static_cast<int>(token >> 24 & 15);
			parameter.shift = shift >= 8 ? shift - 16 : shift;
		}
		else
		{
			parameter.swizzle = token >> 16 & 0xFF;
			parameter.modifier = token >> 24 & 15;
		}

		if (parameter.relative)
			parameter.index = RelativeIndex();

		return parameter;
	}

	static std::string Mask(int mask)
	{
		std::string text;
		for (int component = 0; component < 4; ++component)
		{
			if ((mask & 1 << component) != 0)
				text += kComponents[component];
		}

		return text;
	}

	static std::string Swizzle(UINT swizzle)
	{
		std::string text;
		for (int component = 0; component < 4; ++component)
			text += kComponents[swizzle >> component * 2 & 3];

		return text;
	}

	std::string Constant(const Parameter& parameter)
	{
		const UINT limit = m_isPixel ? Device11::kPixelFloats : Device11::kVertexFloats;

		if (parameter.relative)
		{
			m_out.floatCount = limit;
			return Formatted("c[%s + %u]", parameter.index.c_str(), parameter.number);
		}

		if (m_floatDefinitions.count(parameter.number) != 0)
			return Formatted("d%u", parameter.number);

		if (parameter.number + 1 > m_out.floatCount)
			m_out.floatCount = parameter.number + 1;

		return Formatted("c[%u]", parameter.number);
	}

	std::string Name(const Parameter& parameter)
	{
		switch (parameter.type)
		{
		case D3DSPR_TEMP:
			m_temporaries[parameter.number] = true;
			return Formatted("r%u", parameter.number);
		case D3DSPR_INPUT:
			if (parameter.relative)
				Refuse("it indexes its inputs");

			if (m_isPixel && m_major < 3)
				DeclareInput(D3DDECLUSAGE_COLOR, parameter.number, parameter.number);

			return Formatted("v%u", parameter.number);
		case D3DSPR_CONST:
			return Constant(parameter);
		case D3DSPR_ADDR:
			if (!m_isPixel)
				return "a0";

			m_textureInputs[parameter.number] = true;
			return Formatted("t%u", parameter.number);
		case D3DSPR_RASTOUT:
			return parameter.number == 0 ? "oPosition" : parameter.number == 1 ? "oFog" : "oPointSize";
		case D3DSPR_ATTROUT:
			return Formatted("oInterpolated[%d]", InterpolatorSlot(D3DDECLUSAGE_COLOR, parameter.number));
		case D3DSPR_OUTPUT:
			if (parameter.relative)
				Refuse("it indexes its outputs");

			if (m_major < 3)
				return Formatted("oInterpolated[%d]", InterpolatorSlot(D3DDECLUSAGE_TEXCOORD, parameter.number));

			m_outputs[parameter.number] = true;
			return Formatted("o%u", parameter.number);
		case D3DSPR_COLOROUT:
			m_targets |= 1u << parameter.number;
			return Formatted("oColour%u", parameter.number);
		case D3DSPR_DEPTHOUT:
			m_writesDepth = true;
			return "oDepth";
		case D3DSPR_MISCTYPE:
			return parameter.number == 0 ? "pixel" : "face";
		case D3DSPR_PREDICATE:
			return "p0";
		default:
			Refuse(Formatted("register type %u", parameter.type));
			return "0";
		}
	}

	std::string Modified(const Parameter& parameter, const std::string& value)
	{
		switch (parameter.modifier)
		{
		case D3DSPSM_NONE >> 24:
			return value;
		case D3DSPSM_NEG >> 24:
			return "(-" + value + ")";
		case D3DSPSM_ABS >> 24:
			return "abs(" + value + ")";
		case D3DSPSM_ABSNEG >> 24:
			return "(-abs(" + value + "))";
		case D3DSPSM_NOT >> 24:
			return "(!" + value + ")";
		default:
			Refuse(Formatted("source modifier %u", parameter.modifier));
			return value;
		}
	}

	std::string Text(const Parameter& parameter)
	{
		return Modified(parameter, Name(parameter) + "." + Swizzle(parameter.swizzle));
	}

	std::string Source()
	{
		return Text(Read(false));
	}

	std::string BoolSource()
	{
		const Parameter parameter = Read(false);

		if (parameter.type == D3DSPR_PREDICATE)
			return Modified(parameter, Formatted("p0.%c", kComponents[parameter.swizzle & 3]));

		if (m_boolDefinitions.count(parameter.number) != 0)
			return Modified(parameter, m_boolDefinitions[parameter.number] ? "true" : "false");

		m_out.usesIntegers = true;
		return Modified(parameter, Formatted("(b[%u].%c != 0)", parameter.number / 4, kComponents[parameter.number % 4]));
	}

	std::string IntegerSource()
	{
		const Parameter parameter = Read(false);

		if (m_integerDefinitions.count(parameter.number) != 0)
			return Formatted("n%u", parameter.number);

		m_out.usesIntegers = true;
		return Formatted("i[%u]", parameter.number);
	}

	void Assign(const Parameter& destination, const std::string& value)
	{
		const std::string mask = Mask(destination.mask);
		std::string result = "(" + value + ")." + mask;

		if (destination.shift != 0)
			result = Formatted("(%s * %.9g)", result.c_str(), destination.shift > 0 ? 1 << destination.shift : 1.0 / (1 << -destination.shift));

		if ((destination.modifier & D3DSPDM_SATURATE >> 20) != 0)
			result = "saturate(" + result + ")";

		if (destination.type == D3DSPR_DEPTHOUT)
		{
			Name(destination);
			Line("oDepth = (" + value + ").x;");
			return;
		}

		const std::string target = Name(destination) + "." + mask;

		if (!m_predicate.empty())
			result = "(" + m_predicate + "." + mask + " ? " + result + " : " + target + ")";

		Line(target + " = " + result + ";");
	}

	void DeclareInput(UINT usage, UINT usageIndex, UINT number, int mask = kFullMask)
	{
		for (const Declared& declared : m_inputs)
		{
			if (declared.number == number && declared.usage == usage && declared.usageIndex == usageIndex)
				return;
		}

		m_inputs.push_back({ number, mask, usage, usageIndex });
	}

	void Declare()
	{
		const DWORD usageToken = m_tokens[m_at++];
		const UINT usage = usageToken & 31;
		const UINT usageIndex = usageToken >> 16 & 15;
		const Parameter parameter = Read(true);

		if (parameter.type == D3DSPR_SAMPLER)
		{
			DeclareSampler(parameter.number, usageToken & D3DSP_TEXTURETYPE_MASK);
			return;
		}

		if (parameter.type == D3DSPR_MISCTYPE)
			return;

		if (parameter.type == D3DSPR_OUTPUT)
		{
			m_outputs[parameter.number] = true;
			m_outputUses.push_back({ parameter.number, parameter.mask, usage, usageIndex });
			return;
		}

		if (parameter.type == D3DSPR_ADDR)
		{
			m_textureInputs[parameter.number] = true;
			return;
		}

		DeclareInput(m_isPixel && m_major < 3 ? D3DDECLUSAGE_COLOR : usage,
			m_isPixel && m_major < 3 ? parameter.number : usageIndex, parameter.number, parameter.mask);
	}

	void DeclareSampler(UINT number, DWORD type)
	{
		if (!m_isPixel || (type != D3DSTT_2D && type != D3DSTT_UNKNOWN))
		{
			Refuse(m_isPixel ? "it samples a cube or a volume" : "its vertex shader samples a texture");
			return;
		}

		m_out.samplers |= 1u << number;
	}

	void Sample(DWORD controls)
	{
		const Parameter destination = Read(true);
		const std::string at = Source();
		const Parameter sampler = Read(false);
		const UINT number = sampler.number;
		m_out.samplers |= 1u << number;

		if ((controls & kProject) != 0)
		{
			Assign(destination, Formatted("Swizzled(%u, x%u.Sample(s%u, Nudged(%u, %s.xy / %s.w)))", number, number, number, number, at.c_str(), at.c_str()));
			return;
		}

		if ((controls & kBias) != 0)
		{
			Assign(destination, Formatted("Swizzled(%u, x%u.SampleBias(s%u, Nudged(%u, %s.xy), %s.w))", number, number, number, number, at.c_str(), at.c_str()));
			return;
		}

		Assign(destination, Formatted("Swizzled(%u, x%u.Sample(s%u, Nudged(%u, %s.xy)))", number, number, number, number, at.c_str()));
	}

	void SampleLevel()
	{
		const Parameter destination = Read(true);
		const std::string at = Source();
		const UINT number = Read(false).number;
		m_out.samplers |= 1u << number;
		Assign(destination, Formatted("Swizzled(%u, x%u.SampleLevel(s%u, Nudged(%u, %s.xy), %s.w))", number, number, number, number, at.c_str(), at.c_str()));
	}

	void SampleGradient()
	{
		const Parameter destination = Read(true);
		const std::string at = Source();
		const UINT number = Read(false).number;
		const std::string acrossX = Source();
		const std::string acrossY = Source();
		m_out.samplers |= 1u << number;
		Assign(destination, Formatted("Swizzled(%u, x%u.SampleGrad(s%u, Nudged(%u, %s.xy), %s.xy, %s.xy))", number, number, number, number, at.c_str(),
			acrossX.c_str(), acrossY.c_str()));
	}

	void Multiply(int rows, const char* dot)
	{
		const Parameter destination = Read(true);
		const std::string vector = Source();
		Parameter matrix = Read(false);
		std::string values[4] = { "0", "0", "0", "0" };

		for (int row = 0; row < rows; ++row)
		{
			values[row] = Formatted("%s(%s, %s)", dot, vector.c_str(), Text(matrix).c_str());
			++matrix.number;
		}

		Assign(destination, "float4(" + values[0] + ", " + values[1] + ", " + values[2] + ", " + values[3] + ")");
	}

	static const char* Comparison(DWORD control)
	{
		static const char* const kOperators[] = { "==", ">", "==", ">=", "<", "!=", "<=", "==" };
		return kOperators[control & 7];
	}

	void Define()
	{
		const Parameter destination = Read(true);
		float values[4] = {};
		std::memcpy(values, m_tokens + m_at, sizeof(values));
		m_at += 4;
		m_floatDefinitions[destination.number] = true;
		m_definitions += Formatted("static const float4 d%u = asfloat(uint4(0x%08x, 0x%08x, 0x%08x, 0x%08x));\n", destination.number,
			Bits(values[0]), Bits(values[1]), Bits(values[2]), Bits(values[3]));
	}

	static unsigned Bits(float value)
	{
		unsigned bits = 0;
		std::memcpy(&bits, &value, sizeof(bits));
		return bits;
	}

	void DefineInteger()
	{
		const Parameter destination = Read(true);
		const DWORD* const values = m_tokens + m_at;
		m_at += 4;
		m_integerDefinitions[destination.number] = true;
		m_definitions += Formatted("static const int4 n%u = int4(%d, %d, %d, %d);\n", destination.number, static_cast<int>(values[0]),
			static_cast<int>(values[1]), static_cast<int>(values[2]), static_cast<int>(values[3]));
	}

	void BeginLoop(bool counted)
	{
		if (counted)
			Read(false);

		const std::string range = IntegerSource();
		const int level = m_loops++;
		Line("{");
		++m_depth;

		if (counted)
			Line(Formatted("const int outer%d = aL; aL = %s.y;", level, range.c_str()));

		Line(Formatted("for (int loop%d = 0; loop%d < %s.x; ++loop%d%s)", level, level, range.c_str(), level,
			counted ? (", aL += " + range + ".z").c_str() : ""));
		Line("{");
		++m_depth;
	}

	void EndLoop(bool counted)
	{
		--m_depth;
		Line("}");
		--m_loops;

		if (counted)
			Line(Formatted("aL = outer%d;", m_loops));

		--m_depth;
		Line("}");
	}

	void Kill()
	{
		const Parameter tested = Read(true);
		Line("if (any(" + Name(tested) + "." + Mask(tested.mask) + " < 0.0)) discard;");
	}

	template <typename Build>
	void Compute(Build build)
	{
		const Parameter destination = Read(true);
		Assign(destination, build());
	}

	void Compute1(const char* format)
	{
		Compute([&] { const std::string a = Source(); return Formatted(format, a.c_str()); });
	}

	void Compute2(const char* format)
	{
		Compute([&]
		{
			const std::string a = Source();
			const std::string b = Source();
			return Formatted(format, a.c_str(), b.c_str());
		});
	}

	void Compute3(const char* format)
	{
		Compute([&]
		{
			const std::string a = Source();
			const std::string b = Source();
			const std::string c = Source();
			return Formatted(format, a.c_str(), b.c_str(), c.c_str());
		});
	}

	void MoveToAddress(bool rounds)
	{
		const Parameter destination = Read(true);
		const std::string value = Source();
		const std::string mask = Mask(destination.mask);
		Line(Name(destination) + "." + mask + " = (int4(" + (rounds ? "round(" : "floor(") + value + ")))." + mask + ";");
	}

	void Move()
	{
		const bool toAddress = !m_isPixel && RegisterType(m_tokens[m_at]) == D3DSPR_ADDR;

		if (toAddress)
			MoveToAddress(false);
		else
			Compute1("%s");
	}

	size_t InstructionEnd(DWORD token, UINT opcode) const
	{
		if (m_major >= 2)
			return m_at + (token >> 24 & 15);

		if (opcode == D3DSIO_DEF)
			return m_at + 5;

		size_t end = m_at;
		while (end < m_count && (m_tokens[end] & kParameterBit) != 0)
			++end;

		return end;
	}

	void ReadPredicate(DWORD token, size_t end)
	{
		m_predicate.clear();

		if ((token & kPredicated) == 0)
			return;

		const size_t start = m_at;
		m_at = start + 1;
		const Parameter predicate = Read(false);
		m_predicate = Modified(predicate, "p0." + Swizzle(predicate.swizzle));
		m_shifted.assign(m_tokens + start, m_tokens + end);
		m_shifted.erase(m_shifted.begin() + 1);
	}

	void Instruction()
	{
		const DWORD token = m_tokens[m_at++];
		const UINT opcode = token & 0xFFFF;

		if (opcode == kComment)
		{
			m_at += token >> 16 & 0x7FFF;
			return;
		}

		const size_t end = InstructionEnd(token, opcode);

		if (end > m_count)
		{
			Refuse("it ends inside an instruction");
			return;
		}

		ReadPredicate(token, end);

		if (m_predicate.empty())
		{
			Translate(opcode, token >> 16 & 0xFF);
			m_at = end;
			return;
		}

		const DWORD* const tokens = m_tokens;
		m_tokens = m_shifted.data();
		m_at = 0;
		Translate(opcode, token >> 16 & 0xFF);
		m_tokens = tokens;
		m_at = end;
	}

	void Translate(UINT opcode, DWORD controls)
	{
		switch (opcode)
		{
		case D3DSIO_NOP: return;
		case D3DSIO_DCL: return Declare();
		case D3DSIO_DEF: return Define();
		case D3DSIO_DEFI: return DefineInteger();
		case D3DSIO_DEFB:
		{
			const Parameter destination = Read(true);
			m_boolDefinitions[destination.number] = m_tokens[m_at++] != 0;
			return;
		}
		case D3DSIO_MOV: return Move();
		case D3DSIO_MOVA: return MoveToAddress(true);
		case D3DSIO_ADD: return Compute2("%s + %s");
		case D3DSIO_SUB: return Compute2("%s - %s");
		case D3DSIO_MUL: return Compute2("%s * %s");
		case D3DSIO_MAD: return Compute3("%s * %s + %s");
		case D3DSIO_RCP: return Compute1("Reciprocal(%s.x)");
		case D3DSIO_RSQ: return Compute1("ReciprocalRoot(%s.x)");
		case D3DSIO_DP3: return Compute2("(float4)dot(%s.xyz, %s.xyz)");
		case D3DSIO_DP4: return Compute2("(float4)dot(%s, %s)");
		case D3DSIO_DP2ADD: return Compute3("(float4)(dot(%s.xy, %s.xy) + %s.x)");
		case D3DSIO_MIN: return Compute2("min(%s, %s)");
		case D3DSIO_MAX: return Compute2("max(%s, %s)");
		case D3DSIO_SLT: return Compute2("(float4)(%s < %s)");
		case D3DSIO_SGE: return Compute2("(float4)(%s >= %s)");
		case D3DSIO_EXP:
		case D3DSIO_EXPP: return Compute1("(float4)exp2(%s.x)");
		case D3DSIO_LOG:
		case D3DSIO_LOGP: return Compute1("Logarithm(%s.x)");
		case D3DSIO_LIT: return Compute1("Lit(%s)");
		case D3DSIO_DST:
			return Compute([&]
			{
				const std::string a = Source();
				const std::string b = Source();
				return Formatted("float4(1.0, %s.y * %s.y, %s.z, %s.w)", a.c_str(), b.c_str(), a.c_str(), b.c_str());
			});
		case D3DSIO_LRP:
			return Compute([&]
			{
				const std::string t = Source();
				const std::string a = Source();
				const std::string b = Source();
				return Formatted("%s * (%s - %s) + %s", t.c_str(), a.c_str(), b.c_str(), b.c_str());
			});
		case D3DSIO_FRC: return Compute1("frac(%s)");
		case D3DSIO_M4x4: return Multiply(4, "dot");
		case D3DSIO_M4x3: return Multiply(3, "dot");
		case D3DSIO_M3x4: return Multiply(4, "Dot3");
		case D3DSIO_M3x3: return Multiply(3, "Dot3");
		case D3DSIO_M3x2: return Multiply(2, "Dot3");
		case D3DSIO_POW: return Compute2("(float4)pow(abs(%s.x), %s.x)");
		case D3DSIO_CRS: return Compute2("float4(cross(%s.xyz, %s.xyz), 0.0)");
		case D3DSIO_SGN: return Compute1("float4(sign(%s))");
		case D3DSIO_ABS: return Compute1("abs(%s)");
		case D3DSIO_NRM: return Compute1("Normalised(%s)");
		case D3DSIO_SINCOS: return Compute1("CosineSine(%s.x)");
		case D3DSIO_CMP: return Compute3("(%s >= 0.0 ? %s : %s)");
		case D3DSIO_DSX: return Compute1("ddx(%s)");
		case D3DSIO_DSY: return Compute1("ddy(%s)");
		case D3DSIO_TEX: return Sample(controls);
		case D3DSIO_TEXLDL: return SampleLevel();
		case D3DSIO_TEXLDD: return SampleGradient();
		case D3DSIO_TEXKILL: return Kill();
		case D3DSIO_REP: return BeginLoop(false);
		case D3DSIO_ENDREP: return EndLoop(false);
		case D3DSIO_LOOP: return BeginLoop(true);
		case D3DSIO_ENDLOOP: return EndLoop(true);
		case D3DSIO_IF: return Open("if (" + BoolSource() + ")");
		case D3DSIO_IFC: return Open("if (" + Compared(controls) + ")");
		case D3DSIO_ELSE:
			Close();
			return Open("else");
		case D3DSIO_ENDIF: return Close();
		case D3DSIO_BREAK: return Line("break;");
		case D3DSIO_BREAKC: return Line("if (" + Compared(controls) + ") break;");
		case D3DSIO_BREAKP: return Line("if (" + BoolSource() + ") break;");
		case D3DSIO_SETP:
		{
			const Parameter destination = Read(true);
			const std::string a = Source();
			const std::string b = Source();
			const std::string mask = Mask(destination.mask);
			return Line("p0." + mask + " = (" + a + " " + Comparison(controls) + " " + b + ")." + mask + ";");
		}
		default:
			Refuse(Formatted("instruction %u", opcode));
		}
	}

	std::string Compared(DWORD controls)
	{
		const std::string a = Source();
		const std::string b = Source();
		return a + ".x " + Comparison(controls) + " " + b + ".x";
	}

	void Open(const std::string& head)
	{
		Line(head);
		Line("{");
		++m_depth;
	}

	void Close()
	{
		--m_depth;
		Line("}");
	}

	std::string Registers() const
	{
		std::string text = "\tint4 a0 = 0; int aL = 0; bool4 p0 = false;\n";

		for (const auto& temporary : m_temporaries)
			text += Formatted("\tfloat4 r%u = 0.0;\n", temporary.first);

		return text;
	}

	std::string Interpolated(const Declared& declared, const char* direction)
	{
		const int slot = InterpolatorSlot(declared.usage, declared.usageIndex);

		if (slot < 0)
			Refuse(Formatted("%s usage %u index %u", direction, declared.usage, declared.usageIndex));

		return Formatted("value%d", slot);
	}

	std::string PixelSource()
	{
		std::string text = Device11::SharedDeclarations();
		text += Device11::PixelRules();

		for (UINT number = 0; number < 16; ++number)
		{
			if ((m_out.samplers & 1u << number) != 0)
				text += Formatted("Texture2D x%u : register(t%u); SamplerState s%u : register(s%u);\n", number, number, number, number);
		}

		text += m_definitions;
		text += "struct Output\n{\n";

		m_targets |= 1;
		for (UINT target = 0; target < 4; ++target)
		{
			if ((m_targets & 1u << target) != 0)
				text += Formatted("\tfloat4 colour%u : SV_Target%u;\n", target, target);
		}

		text += m_writesDepth ? "\tfloat depth : SV_Depth;\n};\n" : "};\n";
		text += "Output main(Interpolated input, bool isFront : SV_IsFrontFace)\n{\n";
		text += "\tconst float4 pixel = float4(floor(input.position.xy), input.position.zw);\n";
		text += "\tconst float4 face = isFront ? 1.0 : -1.0;\n";
		text += "\tfloat4 oColour0 = 0.0, oColour1 = 0.0, oColour2 = 0.0, oColour3 = 0.0; float oDepth = 0.0;\n";
		text += PixelInputs();
		text += Registers() + m_body;
		text += "\tKeepOrDiscard(oColour0.a);\n\tOutput output;\n";

		for (UINT target = 0; target < 4; ++target)
		{
			if ((m_targets & 1u << target) != 0)
				text += Formatted("\toutput.colour%u = oColour%u;\n", target, target);
		}

		return text + (m_writesDepth ? "\toutput.depth = oDepth;\n" : "") + "\treturn output;\n}\n";
	}

	std::string PixelInputs()
	{
		std::string text;
		std::map<UINT, bool> named;

		for (const Declared& input : m_inputs)
		{
			if (!named[input.number])
				text += Formatted("\tfloat4 v%u = 0.0;\n", input.number);

			named[input.number] = true;
			const std::string mask = Mask(input.mask);
			const std::string value = "input." + Interpolated(input, "input") + "." + mask;
			text += Formatted("\tv%u.%s = %s;\n", input.number, mask.c_str(), (m_major < 3 ? "saturate(" + value + ")" : value).c_str());
		}

		for (const auto& input : m_textureInputs)
			text += Formatted("\tfloat4 t%u = input.value%d;\n", input.first, InterpolatorSlot(D3DDECLUSAGE_TEXCOORD, input.first));

		return text;
	}

	std::string VertexSource()
	{
		std::string text = Device11::SharedDeclarations();
		std::string attributes = "struct Attributes\n{\n";
		std::string inputs;

		for (const Declared& input : m_inputs)
		{
			const UINT slot = static_cast<UINT>(m_out.inputs.size());
			m_out.inputs.push_back({ slot, input.usage, input.usageIndex });
			text += Formatted("#ifndef TYPE%u\n#define TYPE%u float4\n#endif\n", slot, slot);
			attributes += Formatted("\tTYPE%u a%u : ATTRIBUTE%u;\n", slot, slot, Device11::AttributeIndex(input.usage, input.usageIndex));
			inputs += Formatted("\tconst float4 v%u = (float4)input.a%u;\n", input.number, slot);
		}

		text += m_definitions + attributes + "};\n";
		text += "Interpolated main(Attributes input)\n{\n";
		text += "\tfloat4 oPosition = float4(0.0, 0.0, 0.0, 1.0), oFog = 0.0, oPointSize = 0.0;\n";
		text += Formatted("\tfloat4 oInterpolated[%d] = (float4[%d])0;\n", Device11::kInterpolators, Device11::kInterpolators);

		for (const auto& output : m_outputs)
			text += Formatted("\tfloat4 o%u = 0.0;\n", output.first);

		text += inputs + Registers() + m_body;

		for (const Declared& output : m_outputUses)
			text += OutputCopy(output);

		if (m_major < 3)
			text += "\toInterpolated[0] = saturate(oInterpolated[0]);\n\toInterpolated[1] = saturate(oInterpolated[1]);\n";

		text += "\tInterpolated output;\n";

		for (int slot = 0; slot < Device11::kInterpolators; ++slot)
			text += Formatted("\toutput.value%d = oInterpolated[%d];\n", slot, slot);

		return text + "\toutput.position = oPosition;\n\treturn output;\n}\n";
	}

	std::string OutputCopy(const Declared& output)
	{
		const std::string mask = Mask(output.mask);

		if (output.usage == D3DDECLUSAGE_POSITION && output.usageIndex == 0)
			return Formatted("\toPosition.%s = o%u.%s;\n", mask.c_str(), output.number, mask.c_str());

		if (output.usage == D3DDECLUSAGE_PSIZE)
			return {};

		const int slot = InterpolatorSlot(output.usage, output.usageIndex);

		if (slot < 0)
		{
			Refuse(Formatted("output usage %u index %u", output.usage, output.usageIndex));
			return {};
		}

		return Formatted("\toInterpolated[%d].%s = o%u.%s;\n", slot, mask.c_str(), output.number, mask.c_str());
	}

	const DWORD* m_tokens;
	size_t m_count;
	size_t m_at = 0;
	bool m_isPixel = false;
	int m_major = 0;
	int m_depth = 0;
	int m_loops = 0;
	UINT m_targets = 0;
	bool m_writesDepth = false;
	std::string m_body;
	std::string m_definitions;
	std::string m_predicate;
	std::vector<DWORD> m_shifted;
	std::vector<Declared> m_inputs;
	std::vector<Declared> m_outputUses;
	std::map<UINT, bool> m_temporaries;
	std::map<UINT, bool> m_textureInputs;
	std::map<UINT, bool> m_outputs;
	std::map<UINT, bool> m_floatDefinitions;
	std::map<UINT, bool> m_integerDefinitions;
	std::map<UINT, bool> m_boolDefinitions;
	TranslatedShader m_out;
};

constexpr const char* kShared = R"(
cbuffer Floats : register(b0) { float4 c[256]; };
cbuffer Integers : register(b1) { int4 i[16]; uint4 b[4]; };
cbuffer Frame : register(b2) { float4 toClip; row_major float4x4 transform; };

struct Interpolated
{
	float4 value0 : INTERPOLATED0; float4 value1 : INTERPOLATED1; float4 value2 : INTERPOLATED2; float4 value3 : INTERPOLATED3;
	float4 value4 : INTERPOLATED4; float4 value5 : INTERPOLATED5; float4 value6 : INTERPOLATED6; float4 value7 : INTERPOLATED7;
	float4 value8 : INTERPOLATED8; float4 value9 : INTERPOLATED9; float4 value10 : INTERPOLATED10; float4 value11 : INTERPOLATED11;
	float4 value12 : INTERPOLATED12; float4 value13 : INTERPOLATED13; float4 value14 : INTERPOLATED14; float4 value15 : INTERPOLATED15;
	float4 position : SV_Position;
};

static const float kMost = 3.402823466e+38;

float4 Reciprocal(float value) { return value == 0.0 ? kMost : rcp(value); }
float4 ReciprocalRoot(float value) { return value == 0.0 ? kMost : rsqrt(abs(value)); }
float4 Logarithm(float value) { return value == 0.0 ? -kMost : log2(abs(value)); }
float4 CosineSine(float value) { return float4(cos(value), sin(value), 0.0, 0.0); }
float Dot3(float4 a, float4 b) { return dot(a.xyz, b.xyz); }
float4 Normalised(float4 value) { return value * ReciprocalRoot(dot(value.xyz, value.xyz)); }
float4 Lit(float4 value)
{
	const float power = clamp(value.w, -127.9961, 127.9961);
	return float4(1.0, max(value.x, 0.0), value.x > 0.0 && value.y > 0.0 ? pow(value.y, power) : 0.0, 1.0);
}
)";

constexpr const char* kPixelRules = R"(
cbuffer PixelRules : register(b3) { uint alphaFunction; uint alphaReference; uint2 unusedRules; float4 textureFactor; uint4 missingOnes[16]; float4 nudges[16]; };

float2 Nudged(uint slot, float2 at) { return at + nudges[slot].xy; }
float4 Swizzled(uint slot, float4 value) { return asfloat(asuint(value) | missingOnes[slot]); }

void KeepOrDiscard(float alpha)
{
	if (alphaFunction == 8)
		return;

	const uint level = (uint)round(saturate(alpha) * 255.0);
	const bool kept = (alphaFunction == 2 && level < alphaReference) || (alphaFunction == 3 && level == alphaReference) ||
		(alphaFunction == 4 && level <= alphaReference) || (alphaFunction == 5 && level > alphaReference) ||
		(alphaFunction == 6 && level != alphaReference) || (alphaFunction == 7 && level >= alphaReference);

	if (!kept)
		discard;
}
)";

}

size_t Device11::ShaderTokenCount(const DWORD* tokens)
{
	if (tokens == nullptr)
		return 0;

	size_t at = 1;

	while (tokens[at] != kEnd)
	{
		if ((tokens[at] & 0xFFFF) == kComment)
			at += tokens[at] >> 16 & 0x7FFF;

		++at;
	}

	return at + 1;
}

int Device11::InterpolatorSlot(UINT usage, UINT usageIndex)
{
	if (usage == D3DDECLUSAGE_COLOR && usageIndex < kColours)
		return static_cast<int>(usageIndex);

	if (usage == D3DDECLUSAGE_TEXCOORD && usageIndex < kTexcoords)
		return static_cast<int>(kFirstTexcoord + usageIndex);

	if (usageIndex != 0)
		return -1;

	switch (usage)
	{
	case D3DDECLUSAGE_NORMAL: return 12;
	case D3DDECLUSAGE_TANGENT: return 13;
	case D3DDECLUSAGE_BINORMAL: return 14;
	case D3DDECLUSAGE_FOG: return 15;
	default: return -1;
	}
}

UINT Device11::AttributeIndex(UINT usage, UINT usageIndex)
{
	return usage * 16 + usageIndex;
}

TranslatedShader Device11::TranslateShader(const DWORD* tokens, size_t count)
{
	return Translator(tokens, count).Run();
}

const char* Device11::SharedDeclarations()
{
	return kShared;
}

const char* Device11::PixelRules()
{
	return kPixelRules;
}
