struct CUnityB : CObject {
    int m_value = 0;
    LO6RS_DECLARE_CLASS_CUSTOM_BRIDGES(CUnityB, CObject);
};
LO6RS_BEGIN_CLASS(CUnityB, "Unity B")
LO6RS_PROPERTY(m_value, "Value", integer_type<int>());
LO6RS_END_CLASS()
LO6RS_LINK_CLASS(CUnityB)
LO6RS_DEFINE_UNKNOWN_OBJECT(CUnityB, CUnityUnknownB, "Unknown Unity B")
